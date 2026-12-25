#!/bin/bash
# Poe na VPS os Itens Divinos e o Caminho dos Deuses (divinos.md): modelos, texturas, icones, os 19 itens, os numeros
# do caminho (Divino.txt) e o server.exe que os conhece. Um Divino.txt que ja estiver na VPS fica como esta.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/divinos/atualizar.sh -o /root/divinos.sh && bash /root/divinos.sh
#
# O Nomes.txt anterior fica em /opt/priston/backup-divinos-<data>. Reinicia o jogo. A troca do server.exe, o reinicio e a volta automatica se a porta 10017 nao abrir
# sao do npc-teste.sh. Pode rodar de novo sem problema.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
export RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
EXE=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest/server.exe
BK=$DIR/backup-divinos-$(date +%Y%m%d-%H%M%S)
G=$(ls -d "$DIR"/[Gg]ame[Ss]erver | head -1); O=$(ls -d "$G"/[Oo]pen[Ii]tem | head -1); N=$(ls -d "$O"/[Nn]ame | head -1)
[ -d "$DIR/data/char/tmABCD" ] && [ -d "$O" ] && [ -d "$N" ] || { echo "ERRO: nao achei as pastas do jogo, nada mudou"; exit 1; }

echo "Itens Divinos 1/3: baixando (16 MB)..."
export T=/root/divinos-baixados; mkdir -p $T; cd $T || exit 1
curl -fsSL -o exe "$EXE" && curl -fsSL -o npc-teste.sh "$RAW/tools/npc-teste/npc-teste.sh" \
  && curl -fsSL -o lista.txt "$RAW/tools/divinos/arquivos.txt" && curl -fsSL -o Nomes.txt "$RAW/%5Bproject%5D/dist/server/Nomes.txt" \
  && curl -fsSL -o Divino.txt "$RAW/%5Bproject%5D/dist/server/Divino.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -aq 'Divine Vambrace' exe || { echo "O programa novo ainda nao ficou pronto, nada mudou. Rode de novo em 10 minutos."; exit 1; }
baixar() { mkdir -p "$T/$(dirname "$1")"; u=${1//\[/%5B}; curl -fsSL --retry 3 -o "$T/$1" "$RAW/${u//\]/%5D}"; }
export -f baixar
# so baixa o que falta (rodar de novo continua de onde parou)
b2sum -l 64 -c lista.txt 2>/dev/null | grep -v ': OK$' | sed 's/: FAILED.*$//' | tr '\n' '\0' | xargs -0 -r -P 8 -I{} bash -c 'baixar "$1"' _ {}
b2sum -l 64 -c --quiet lista.txt >/dev/null 2>&1 || { echo "FALTOU ARQUIVO no download, nada mudou. Rode de novo."; exit 1; }

echo "Itens Divinos 2/3: colocando os arquivos..."
cd "$DIR"; mkdir -p "$BK"
cp -rf $T/data/. "$DIR/data"/
S="$T/[project]/dist/server/GameServer/OpenItem"
cp -f "$S"/*.txt "$O"/; cp -f "$S"/name/* "$N"/
chmod -R a+rX "$DIR/data/char/tmABCD" "$DIR/data/image/Sinimage/Items"
cp -f Nomes.txt "$BK"/ 2>/dev/null; cp -f $T/Nomes.txt Nomes.txt
[ -f Divino.txt ] || cp -f $T/Divino.txt Divino.txt

echo "Itens Divinos 3/3: programa novo, com reinicio..."
cp -f $T/npc-teste.sh /root/npc-teste.sh; rm -rf $T
bash /root/npc-teste.sh atualizar
