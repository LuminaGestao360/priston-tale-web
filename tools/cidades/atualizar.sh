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

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -s server.exe ] || { echo "ERRO: nao achei o server.exe, nada mudou"; exit 1; }
if pgrep -f '^bash /root/(noite|conjuntos|trajes|telas|npc-teste|masmorras|casamento|armazem|queda|loja|ordens-npc|nivel)\.sh' >/dev/null; then
  echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode de novo."; exit 1
fi
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
M=$R/tools
T=$(mktemp -d /tmp/cidades.XXXXXX); trap 'rm -rf "$T"' EXIT
BK=$DIR/backup-cidades-$(date +%Y%m%d-%H%M%S)

parar() { systemctl stop priston; pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
ligar() { systemctl restart priston; for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done; return 1; }
mapas() { find "$DIR" -maxdepth 3 -ipath '*/gameserver/field/*' \( -iname 'village-2.ase.spc' -o -iname 'pilai.ase.spc' -o -iname 'forever-fall-01.ase.spc' \) -not -path '*/backup-*'; }
# caminho de $1 dentro de /opt/priston com as letras maiusculas e minusculas que a VPS ja usa
real() {
  local d=. p r; local IFS=/
  for p in $1; do r=$(find "$d" -maxdepth 1 -mindepth 1 -iname "$p" -printf '%f\n' 2>/dev/null | head -1); d="$d/${r:-$p}"; done
  echo "${d#./}"
}

echo "1/3 Baixando e conferindo..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll \
  && curl -fsSL --retry 3 -o "$T/npc_teste.py" $M/npc-teste/npc_teste.py \
  && curl -fsSL --retry 3 -o "$T/npc_casamento.py" $M/casamento/npc_casamento.py \
  && curl -fsSL --retry 3 -o "$T/npc_pets.py" $M/pets/npc_pets.py \
  && curl -fsSL --retry 3 -o "$T/pets.txt" $M/pets/arquivos.txt \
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
parar
tar czf "$BK/contas.tgz" "$DS" || { echo "NAO CONSEGUI COPIAR AS CONTAS (disco cheio?). Nada mudou, religando."; ligar; exit 1; }

echo "3/3 Trocando e ligando (ate 2 minutos)..."
if python3 "$T/npc_cidades.py" aplicar "$DIR" "$BK/mapas" >/dev/null; then
  if cp -rf "$T/novo/." "$DIR"/ && cp -f "$T/server.exe" "$T/SDL2.dll" "$DIR"/ && ligar; then echo "PRONTO! Servidor no ar com os NPCs no lugar novo."; exit 0; fi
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
