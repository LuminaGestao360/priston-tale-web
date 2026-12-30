#!/bin/bash
# Um comando so para por na VPS tudo o que entrou na main: server.exe, Masmorras (niveis 20 a 200), Grandes Cacadas,
# Missoes diarias do nivel 10, Jornada ate o nivel 145, Auras, Pets, PVP, lojinhas abertas com o dono offline, montarias e, no fim, os conjuntos 150 a 200 (tools/conjuntos/atualizar.sh, com os .inx corrigidos), os trajes (tools/trajes/atualizar.sh)
# e as telas de carregamento em portugues (tools/telas-pt/atualizar.sh). Rodar ANTES do Publish no Lovable.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/noite/atualizar.sh -o /root/noite.sh && bash /root/noite.sh
#
# Pode rodar quantas vezes quiser, tendo rodado antes ou nao os scripts de cada parte. So baixa os modelos que faltam.
# Contas, personagens e tudo que muda ficam em /opt/priston/backup-noite-<data>. Se a porta 10017 nao abrir em
# 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
T=$(mktemp -d /tmp/noite.XXXXXX)
BK=$DIR/backup-noite-$(date +%Y%m%d-%H%M%S)
TXT="Masmorras.txt Cacadas.txt Jornada.txt Daily.txt Mare.txt Auras.txt Contratos.txt Torneio.txt MonsterLoad.txt MonsterLimit.txt StageSkip.txt TrajesDrop.txt Asas.txt Pets.txt Pvp.txt Forca.txt Cartas.txt"

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU O DOWNLOAD ($1), nada mudou. Rode de novo."; rm -rf "$T"; exit 1; }
# baixa a lista $1 (um caminho por linha) de $2 para a pasta $3, 8 por vez
baixar() { [ -s "$1" ] || return 0; xargs -d '\n' -a "$1" -P 8 -I{} bash -c 'curl -fsSL --retry 3 --create-dirs -o "$3/$1" "$2/${1// /%20}"' _ {} "$2" "$3"; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}

G=$(ls -d [Gg]ame[Ss]erver 2>/dev/null | head -1); DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)
[ -n "$G" ] && [ -n "$DS" ] || { echo "ERRO: nao achei as pastas do servidor, nada mudou"; exit 1; }
MON=$(ls -d "$G"/[Mm]onster | head -1); FLD=$(ls -d "$G"/[Ff]ield | head -1)
[ -d "$MON" ] && [ -d "$FLD" ] || { echo "ERRO: nao achei as pastas de monstros e mapas, nada mudou"; exit 1; }

echo "1/4 Baixando (ate 120 MB na primeira vez)..."
mkdir -p "$T/novo/$MON" "$T/novo/$FLD"
# o programa e gerado uns 6 minutos depois de cada mudanca: se ainda for o anterior, espera em vez de recusar
baixarprog() { curl -fsSL --retry 3 -o "$T/novo/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/novo/SDL2.dll" $U/SDL2.dll; }
progcerto() {
  grep -aqF '#PTDAILY|H|B|' "$T/novo/server.exe" && grep -aqF '#PTDAILY|H|N|' "$T/novo/server.exe" && grep -aq 'Limite de 3 cristais' "$T/novo/server.exe" && grep -aq 'DROP-ESCALA-10M' "$T/novo/server.exe" && grep -aq 'EXP-TETO-2B' "$T/novo/server.exe" && grep -aq 'EXP-CONTA-64' "$T/novo/server.exe" && grep -aq 'PACOTES-3000' "$T/novo/server.exe" && grep -aqF '#PTDAILY|DIA|' "$T/novo/server.exe" && grep -aq 'LEMBRANCAS' "$T/novo/server.exe" && grep -aq 'Seu amor est' "$T/novo/server.exe" && grep -aq 'CLASSE40-NOVAS' "$T/novo/server.exe" && grep -aq 'CA578' "$T/novo/server.exe" && grep -aqF '/gm_estado' "$T/novo/server.exe" && grep -aq 'TrajesDrop.txt' "$T/novo/server.exe" && grep -aqF 'gemas_aura' "$T/novo/server.exe" && grep -aqF '/casamento_casais' "$T/novo/server.exe" && grep -aqF '#PTDAILY|PET|' "$T/novo/server.exe" && grep -aqF '#PTAPOSTA|' "$T/novo/server.exe" && grep -aqF '#PTDAILY|LJ|' "$T/novo/server.exe" && grep -aqF '#PTDAILY|D|N|' "$T/novo/server.exe"
}
baixarprog 2>/dev/null || true
for i in $(seq 1 30); do
  progcerto && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (ate 15 minutos, o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixarprog 2>/dev/null || true
done
progcerto || falhou "o programa novo nao ficou pronto em 15 minutos, avise na conversa"
for f in $TXT; do curl -fsSL --retry 3 -o "$T/novo/$f" "$R/$f" || falhou "$f"; done
# armas da missao de classe do nivel 40 da Assassina, do Xama e do Artista Marcial (so as que faltam)
OI=$(ls -d "$G"/[Oo]pen[Ii]tem 2>/dev/null | head -1); [ -n "$OI" ] || falhou "pasta dos itens"
ON=$(ls -d "$OI"/[Nn]ame 2>/dev/null | head -1); [ -n "$ON" ] || ON=$OI/name
for f in 2_WD109 2_WN109 2_WV109; do
  [ -s "$OI/$f.txt" ] || curl -fsSL --retry 3 --create-dirs -o "$T/novo/$OI/$f.txt" "$R/GameServer/OpenItem/$f.txt" || falhou "$f"
  [ -s "$ON/$f.zhoon" ] || curl -fsSL --retry 3 --create-dirs -o "$T/novo/$ON/$f.zhoon" "$R/GameServer/OpenItem/name/$f.zhoon" || falhou "$f"
done
# avisos de Bellatra e Ardor em portugues (so se a pasta existir)
if [ -d Bellatra ]; then for f in bellatra.ini ardor.ini; do mkdir -p "$T/novo/Bellatra"; curl -fsSL --retry 3 -o "$T/novo/Bellatra/$f" "$R/Bellatra/$f" || falhou "$f"; done; fi
grep -q '^cacada ' "$T/novo/Cacadas.txt" && grep -q '^capitulo 12 ' "$T/novo/Jornada.txt" && grep -q '^dia10 ' "$T/novo/Daily.txt" && grep -q '^mapa ' "$T/novo/Daily.txt" || falhou "listas do jogo"
curl -fsSL --retry 3 -o "$T/s1.txt" $M/tools/masmorras/arquivos-servidor.txt && curl -fsSL --retry 3 -o "$T/s2.txt" $M/tools/cacadas/arquivos-servidor.txt \
  && curl -fsSL --retry 3 -o "$T/m1.txt" $M/tools/masmorras/arquivos-modelos.txt && curl -fsSL --retry 3 -o "$T/lista.txt" $M/data_manifest.txt || falhou "listas"
curl -fsSL --retry 3 -o "$T/s3.txt" $M/tools/pvp/arquivos-servidor.txt || falhou "listas"
cat "$T/s1.txt" "$T/s2.txt" "$T/s3.txt" | grep '^GameServer/' | sort -u > "$T/s.txt"
baixar "$T/s.txt" "$R" "$T/srv" || falhou "monstros"
cp -f "$T"/srv/GameServer/Monster/* "$T/novo/$MON"/ && cp -f "$T"/srv/GameServer/Field/* "$T/novo/$FLD"/ || falhou "monstros"
# Velho do Saco: de hora em hora em tres mapas, e o nome dele (os arquivos com o nome que ja tem na VPS)
trocar() { # $1 pasta no servidor, $2 caminho no repositorio, $3 arquivo
  D=$(find "$1" -maxdepth 1 -iname "$3" 2>/dev/null | head -1); [ -n "$D" ] || D="$1/$3"
  curl -fsSL --retry 3 --create-dirs -o "$T/novo/$D" "$R/GameServer/$2/$3" || falhou "$3"
}
MN=$(ls -d "$MON"/[Nn]ame 2>/dev/null | head -1); [ -n "$MN" ] || MN=$MON/name
for f in Fore-2 Ruin-1 De-1; do trocar "$FLD" Field "$f.ase.spm"; done
for f in A B C D; do trocar "$MN" Monster/name "Santagoblin-$f.zhoon"; done
# modelos: o servidor le de $DIR/char, a pagina de $DIR/data/char. So o que falta em um dos dois
while read -r f; do [ -s "$f" ] && { [ ! -d data/char/monster ] || [ -s "data/$f" ]; } || echo "$f"; done < "$T/m1.txt" > "$T/m.txt"
baixar "$T/m.txt" "$M/data" "$T/mod" || falhou "modelos"
if [ -d "$T/mod" ]; then
  cp -rf "$T/mod/." "$T/novo"/
  [ -d data/char/monster ] && mkdir -p "$T/novo/data" && cp -rf "$T/mod/." "$T/novo/data"/
fi
# mapas do PVP (pvp.md): a arena nova e os dois da Zona de Guerra. O servidor le de Field, a pagina de data/Field
FS=$(ls -d [Ff]ield 2>/dev/null | head -1); [ -n "$FS" ] || falhou "pasta dos mapas"
for f in R_Ground/R_Ground2.smd old/castle/o_castle.smd old/forest/o_village-2f.smd; do
  for d in "$FS" data/Field; do
    [ "$d" = "$FS" ] || [ -d "$d" ] || continue
    [ -n "$(find "$d" -ipath "$d/$f" -size +0 2>/dev/null)" ] && continue
    # a pasta com o nome que ja tem na VPS
    P=$(find "$d" -type d -ipath "$d/${f%/*}" 2>/dev/null | head -1); [ -n "$P" ] || P="$d/${f%/*}"
    curl -fsSL --retry 3 --create-dirs -o "$T/novo/$P/${f##*/}" "$M/data/Field/$f" || falhou "mapa ${f##*/}"
  done
done
# efeitos e icones das montarias
if [ -d data/Effect ]; then
  grep -E '^(Effect/Particle/Script/Montaria|image/Sinimage/Items/Event/itSP1[89])' "$T/lista.txt" | cut -f1 > "$T/mt.txt"
  baixar "$T/mt.txt" "$M/data" "$T/novo/data" || falhou "montarias"
fi
# Refugio dos Companheiros (Lyra em Ricarten, Theo em Pillai): os mapas das cidades com os NPCs novos, feitos numa copia
curl -fsSL --retry 3 -o "$T/npc_teste.py" $M/tools/npc-teste/npc_teste.py && curl -fsSL --retry 3 -o "$T/npc_pets.py" $M/tools/pets/npc_pets.py || falhou "Refugio"
NP=$(ls -d "$G"/[Nn][Pp][Cc] | head -1); [ -n "$NP" ] || falhou "pasta dos NPCs"
for f in village-2.ase.spc pilai.ase.spc; do
  C=$(find "$FLD" -maxdepth 1 -iname "$f" | head -1); [ -n "$C" ] || falhou "$f"
  cp -f "$C" "$T/novo/$C"
done
for f in lyra theo hopy kakoa lobo; do curl -fsSL --retry 3 --create-dirs -o "$T/novo/$NP/refugio-$f.npc" "$R/GameServer/NPC/refugio-$f.npc" || falhou "refugio-$f"; done
python3 "$T/npc_pets.py" ligar "$T/novo" || falhou "Refugio"
# modelos dos pets, que so a pagina usa (quase todos ja estao la)
if [ -d data/char/monster ]; then
  curl -fsSL --retry 3 -o "$T/p1.txt" $M/tools/pets/arquivos.txt || falhou "lista dos pets"
  while read -r f; do [ -s "data/$f" ] || echo "$f"; done < "$T/p1.txt" > "$T/p.txt"
  baixar "$T/p.txt" "$M/data" "$T/novo/data" || falhou "pets"
fi
[ -d "$T/novo/data" ] && chmod -R a+rX "$T/novo/data"

echo "2/4 Parando o servidor e copiando contas e personagens para $BK..."
mkdir -p "$BK/arquivos"; : > "$BK/novos.txt"
parar
copiar() {
  tar czf "$BK/contas.tgz" "$DS" || return 1
  while read -r f; do
    if [ -f "$f" ]; then cp -f --parents "$f" "$BK/arquivos"/ || return 1; else echo "$f" >> "$BK/novos.txt"; fi
  done < <(cd "$T/novo" && find . -type f | sed 's#^\./##')
}
if ! copiar; then
  echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou, religando o servidor."
  rm -rf "$T" "$BK"; religar; exit 1
fi

echo "3/4 Trocando os arquivos..."
cp -rf "$T/novo/." "$DIR"/

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if ! religar; then
  echo "NAO ABRIU, voltando o anterior..."
  parar
  while read -r f; do rm -f "$DIR/$f"; done < "$BK/novos.txt"
  cp -rf "$BK/arquivos/." "$DIR"/
  rm -rf "$T"
  religar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
  exit 1
fi
rm -rf "$T"
echo "Servidor no ar com PVP, Pets, Masmorras, Cacadas, Missoes e Jornada. Agora os conjuntos e os trajes..."

curl -fsSL -o /root/conjuntos.sh $M/tools/conjuntos/atualizar.sh && bash /root/conjuntos.sh || echo "Os conjuntos nao entraram, o resto entrou. Mande um print para o Claude."
curl -fsSL -o /root/trajes.sh $M/tools/trajes/atualizar.sh && bash /root/trajes.sh || echo "Os trajes nao entraram, o resto entrou. Mande um print para o Claude."
curl -fsSL -o /root/telas.sh $M/tools/telas-pt/atualizar.sh && bash /root/telas.sh || echo "As telas de carregamento nao entraram, o resto entrou. Mande um print para o Claude."
curl -fsSL -o /root/primeira-hora.sh $M/tools/primeira-hora/atualizar.sh && bash /root/primeira-hora.sh || echo "A primeira hora nova nao entrou, o resto entrou. Mande um print para o Claude."
if ss -ltn | grep -q ':10017'; then echo "TUDO PRONTO! Servidor no ar. Agora aperte Publish no Lovable."
else echo "O servidor nao esta no ar. Mande um print para o Claude."; fi
