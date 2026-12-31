#!/bin/bash
# Arruma os NPCs das cidades na VPS (npc-cidades.md): Sacerdote do Templo na ponte de Ricarten, Ajudante Pria no
# portao (em portugues), Tratador e bichos soltos na praca, missoes da Stella e da Flautista Noa. Traz o server.exe
# novo e tudo o que estiver em tools/cidades/arquivos.txt.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/cidades/atualizar.sh -o /root/cidades.sh && bash /root/cidades.sh
#
# Pode rodar de novo quando quiser: se nada mudou, o servidor nao reinicia. O que muda fica copiado em
# /opt/priston/backup-cidades-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.
# Antes de trocar, o servidor fecha pelo proprio menu (sair.exe), que grava todos os personagens. Se isso falhar com
# gente no jogo, nada muda; COM_JOGADORES=1 na frente do bash troca assim mesmo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -s server.exe ] || { echo "ERRO: nao achei o server.exe, nada mudou"; exit 1; }
if pgrep -f '^bash (/root|/opt/priston/painel)/(ligar-online|noite|conjuntos|trajes|telas|npc-teste|masmorras|casamento|armazem|queda|loja|ordens-npc|nivel)\.sh' >/dev/null; then
  echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode de novo."; exit 1
fi
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
M=$R/tools
T=$(mktemp -d /tmp/cidades.XXXXXX); trap 'rm -rf "$T"' EXIT
# download cortado no meio tambem e repetido (o --retry sozinho nao repete esse caso)
if curl --help all 2>/dev/null | grep -q retry-all-errors; then echo retry-all-errors > "$T/.curlrc"; export CURL_HOME=$T; fi
BK=$DIR/backup-cidades-$(date +%Y%m%d-%H%M%S)

parar() { systemctl stop priston; pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
ligar() { systemctl restart priston; for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done; return 1; }
# quantos estao no jogo agora, pelo contador do server.exe (vazio = nao da para saber)
online() { python3 -c 'import glob,json,time
r = json.load(open(glob.glob("[Dd]ata[Ss]erver/players-online.json")[0]))
if 0 <= time.time() - r["at"] <= 90: print(int(r["online"]))' 2>/dev/null; }
# fecha o server.exe pelo menu Quit, no mesmo Wine e na mesma tela dele: ele grava todos os personagens e sai
salvar() {
  local p e u
  for p in $(pgrep -f 'server\.exe'); do
    grep -qz '^DISPLAY=' /proc/$p/environ 2>/dev/null || continue  # o xvfb-run e o Xvfb nao tem tela, o jogo tem
    mapfile -d '' -t e < <(grep -zvE '^WINE(LOADERNOEXEC|PRELOADRESERVE|SERVERSOCKET)=' /proc/$p/environ); u=$(stat -c %U /proc/$p)
    (cd /; timeout 30 runuser -u "$u" -- env -i "${e[@]}" wine "$T/sair.exe" >/dev/null 2>&1) || return 1
    for _ in $(seq 1 60); do kill -0 "$p" 2>/dev/null || return 0; sleep 1; done
    return 1
  done
  return 1
}
mapas() { find "$DIR" -maxdepth 3 -ipath '*/gameserver/field/*' \( -iname 'village-2.ase.spc' -o -iname 'pilai.ase.spc' -o -iname 'forever-fall-01.ase.spc' \) -not -path '*/backup-*'; }
# caminho de $1 dentro de /opt/priston com as letras maiusculas e minusculas que a VPS ja usa
real() {
  local d=. p r; local IFS=/
  for p in $1; do r=$(find "$d" -maxdepth 1 -mindepth 1 -iname "$p" -printf '%f\n' 2>/dev/null | head -1); d="$d/${r:-$p}"; done
  echo "${d#./}"
}

# Poe o aviso na tela de quem esta jogando e espera 15 segundos (o server.exe no ar le DataServer/aviso.txt)
avisar() {
  grep -aqF 'aviso.txt' "$DIR/server.exe" 2>/dev/null || return 0
  [ "$(online)" = 0 ] && return 0
  local ds s; ds=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)
  echo "Avisando os jogadores (15 segundos)..."
  for s in 15 10 5; do
    printf 'O servidor vai atualizar em %s segundos! Saia do combate. Volte em 2 minutos.\n' $s > "$ds/aviso.tmp" && mv -f "$ds/aviso.tmp" "$ds/aviso.txt"
    sleep 5
  done
  rm -f "$ds/aviso.txt"
}

echo "1/3 Baixando e conferindo..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll \
  && curl -fsSL --retry 3 -o "$T/npc_teste.py" $M/npc-teste/npc_teste.py \
  && curl -fsSL --retry 3 -o "$T/npc_casamento.py" $M/casamento/npc_casamento.py \
  && curl -fsSL --retry 3 -o "$T/npc_pets.py" $M/pets/npc_pets.py \
  && curl -fsSL --retry 3 -o "$T/pets.txt" $M/pets/arquivos.txt \
  && curl -fsSL --retry 3 -o "$T/sair.exe" $M/cidades/sair.exe \
  && curl -fsSL --retry 3 -o "$T/npc_cidades.py" $M/cidades/npc_cidades.py \
  && curl -fsSL --retry 3 -o "$T/arquivos.txt" $M/cidades/arquivos.txt || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
while read -r t; do
  grep -aqF -- "$t" "$T/server.exe" || { echo "O programa novo ainda nao ficou pronto, nada mudou. Tente em 10 minutos."; exit 1; }
done < <(sed -n 's/^marca //p' "$T/arquivos.txt")
grep -E '^(\[project\]/dist/server|data)/' "$T/arquivos.txt" > "$T/lista.txt"
[ -s "$T/lista.txt" ] || { echo "A lista de arquivos veio vazia, nada mudou. Rode de novo."; exit 1; }
sed 's/\[/%5B/; s/\]/%5D/; s/ /%20/g' "$T/lista.txt" | xargs -P 8 -I{} curl -fsSL --retry 3 --create-dirs -o "$T/baixado/{}" "$R/{}" || { echo "FALHOU O DOWNLOAD DOS ARQUIVOS, nada mudou. Rode de novo."; exit 1; }
# so fica em $T/novo o que e diferente do que a VPS ja tem
while read -r f; do
  o="$T/baixado/$(echo "$f" | sed 's/\[/%5B/; s/\]/%5D/; s/ /%20/g')"; d=$(real "${f#\[project\]/dist/server/}")
  [ -s "$o" ] || { echo "FALTOU $f, nada mudou. Rode de novo."; exit 1; }
  cmp -s "$o" "$d" || { mkdir -p "$T/novo/$(dirname "$d")" && cp -f "$o" "$T/novo/$d"; }
done < "$T/lista.txt"
# modelos dos pets que faltarem (so a pagina usa), como no tools/noite/atualizar.sh
if [ -d data/char/monster ]; then
  while read -r f; do [ -s "data/$f" ] || echo "$f"; done < "$T/pets.txt" > "$T/pets-faltam.txt"
  [ ! -s "$T/pets-faltam.txt" ] || xargs -d '\n' -a "$T/pets-faltam.txt" -P 8 -I{} bash -c 'curl -fsSL --retry 3 --create-dirs -o "$2/$1" "$3/${1// /%20}"' _ {} "$T/novo/data" "$R/data" \
    || { echo "FALHOU O DOWNLOAD DOS PETS, nada mudou. Rode de novo."; exit 1; }
fi
# painel do dono: a versao que mostra os jogadores online, so se a VPS ainda nao tiver
if [ -f painel/exportar.py ] && ! grep -q 'def read_presence(now)' painel/exportar.py; then
  if curl -fsSL --retry 3 -o "$T/exportar.py" https://eternalpriston.lovable.app/api/public/vps/exportar-painel.py \
    && grep -q 'def read_presence(now)' "$T/exportar.py" && python3 -c 'import sys; compile(open(sys.argv[1]).read(), "exportar.py", "exec")' "$T/exportar.py"
  then mkdir -p "$T/novo/painel" && cp -f "$T/exportar.py" "$T/novo/painel/exportar.py"
  else echo "Aviso: o painel com os jogadores online nao baixou. O resto continua."; fi
fi
[ ! -d "$T/novo" ] || chmod -R a+rX "$T/novo"

# ensaio numa copia: confere os mapas antes de parar o jogo e ve se ha algo para mudar
mkdir -p "$T/ensaio/GameServer/Field"
mapas | while read -r f; do cp -f "$f" "$T/ensaio/GameServer/Field/"; done
python3 "$T/npc_cidades.py" aplicar "$T/ensaio" "$T/ensaio-antes" || { echo "ERRO nos mapas, nada mudou. Mande um print para o Claude."; exit 1; }
if [ ! -d "$T/ensaio-antes" ] && [ ! -d "$T/novo" ] && cmp -s "$T/server.exe" server.exe; then echo "PRONTO! Ja estava tudo no lugar, o servidor nao reiniciou."; exit 0; fi

echo "2/3 Copiando o que muda para $BK..."
DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1); [ -n "$DS" ] || { echo "Nao achei a pasta DataServer. Nada mudou."; exit 1; }
mkdir -p "$BK/mapas" && cp -f server.exe "$BK"/ && { [ ! -f SDL2.dll ] || cp -f SDL2.dll "$BK"/; } || { echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou."; exit 1; }
mkdir -p "$T/novo" "$BK/arquivos"; (cd "$T/novo" && find . -type f | sed 's#^\./##') > "$T/mudam.txt"; : > "$BK/novos.txt"
while read -r f; do
  if [ -f "$f" ]; then cp -f --parents "$f" "$BK/arquivos"/ || { echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou."; exit 1; }
  else echo "$f" >> "$BK/novos.txt"; fi
done < "$T/mudam.txt"
avisar
N=$(online); echo "Gravando os personagens antes de reiniciar (${N:-?} no jogo)..."
chmod 755 "$T"; chmod 644 "$T/sair.exe"
if salvar; then echo "Personagens gravados."
elif [ "${N:-0}" -gt 0 ] && [ "${COM_JOGADORES:-0}" != 1 ]; then
  echo "NAO CONSEGUI GRAVAR e ha $N no jogo. Nada mudou. Peca para sairem pelo menu do jogo e rode de novo."; exit 1
else echo "Aviso: o servidor nao fechou pelo menu, vou parar do jeito antigo."; fi
parar
tar czf "$BK/contas.tgz" "$DS" || { echo "NAO CONSEGUI COPIAR AS CONTAS (disco cheio?). Nada mudou, religando."; ligar; exit 1; }

echo "3/3 Trocando e ligando (ate 2 minutos)..."
if python3 "$T/npc_cidades.py" aplicar "$DIR" "$BK/mapas" >/dev/null; then
  if cp -rf "$T/novo/." "$DIR"/ && cp -f "$T/server.exe" "$T/SDL2.dll" "$DIR"/ && ligar; then systemctl start priston-painel.service 2>/dev/null; echo "PRONTO! Servidor no ar com os NPCs no lugar novo."; exit 0; fi
fi
echo "NAO DEU CERTO, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$DIR"/; [ ! -f "$BK/SDL2.dll" ] || cp -f "$BK/SDL2.dll" "$DIR"/
while read -r f; do rm -f "$DIR/$f"; done < "$BK/novos.txt"
cp -rf "$BK/arquivos/." "$DIR"/
mapas | while read -r f; do [ ! -f "$BK/mapas/$(basename "$f")" ] || cp -f "$BK/mapas/$(basename "$f")" "$f"; done
if ligar; then echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude."
else echo "NAO VOLTOU. Mande um print para o Claude."; fi
exit 1
