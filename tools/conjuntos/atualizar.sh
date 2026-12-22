#!/bin/bash
# Liga os conjuntos do nivel 150 a 200 na VPS: imagens e modelos, itens, onde caem e server.exe novo.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/conjuntos/atualizar.sh -o /root/conjuntos.sh && bash /root/conjuntos.sh
#
# Faz backup do que muda em /opt/priston/backup-conjuntos-<data>. Se o servidor nao abrir a porta
# 10017 em 2 minutos, volta sozinho os arquivos antigos. Pode rodar de novo sem problema.
DIR=/opt/priston; D=$DIR/data
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -d "$D/image/Sinimage/Items" ] || { echo "ERRO: nao achei a pasta de imagens do jogo"; exit 1; }
G=$(ls -d "$DIR"/[Gg]ame[Ss]erver | head -1)
O=$(ls -d "$G"/[Oo]pen[Ii]tem | head -1); N=$(ls -d "$O"/[Nn]ame | head -1); M=$(ls -d "$G"/[Mm]onster | head -1)
[ -d "$O" ] && [ -d "$N" ] && [ -d "$M" ] || { echo "ERRO: nao achei as pastas do servidor"; exit 1; }
export R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
export T=/root/conjuntos-baixados; mkdir -p $T
BK=$DIR/backup-conjuntos-$(date +%Y%m%d-%H%M%S)
parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando (uns 105 MB, 1 a 3 minutos)..."
curl -fsSL -o $T/lista.txt $R/tools/conjuntos/arquivos.txt && curl -fsSL -o $T/t.exe $U/server.exe && curl -fsSL -o $T/t.dll $U/SDL2.dll \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
baixar() {
  mkdir -p "$T/$(dirname "$1")"
  u=${1//\[/%5B}; u=${u//\]/%5D}
  curl -fsSL --retry 3 -o "$T/$1" "$R/$u"
}
export -f baixar
cd $T
# so baixa o que ainda nao esta certo na pasta (rodar de novo continua de onde parou)
b2sum -l 64 -c lista.txt 2>/dev/null | grep -v ': OK$' | sed 's/: FAILED.*$//' | tr '\n' '\0' | xargs -0 -r -P 8 -I{} bash -c 'baixar "$1"' _ {}
b2sum -l 64 -c --quiet lista.txt >/dev/null 2>&1 || { echo "FALTOU ARQUIVO no download, nada mudou. Rode de novo."; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
cd "$DIR"; mkdir -p "$BK/Monster"
cp -f server.exe SDL2.dll "$BK"/
S="$T/[project]/dist/server/GameServer"
for f in "$S"/Monster/*.inf; do b=$(basename "$f"); [ -f "$M/$b" ] && cp -f "$M/$b" "$BK/Monster/"; done
parar

echo "3/4 Trocando os arquivos..."
cp -rf $T/data/. "$D"/
cp -f "$S"/OpenItem/*.txt "$O"/; cp -f "$S"/OpenItem/name/* "$N"/; cp -f "$S"/Monster/*.inf "$M"/
chmod -R a+rX "$D/image/Sinimage/Items" "$D/char/tmABCD"
cp -f $T/t.exe server.exe; cp -f $T/t.dll SDL2.dll

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    rm -rf $T
    echo "PRONTO! Servidor no ar em $((i*3))s. Conjuntos do nivel 150 a 200 ligados."
    exit 0
  fi
  sleep 3
done
echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/; cp -f "$BK"/Monster/*.inf "$M"/ 2>/dev/null
for f in "$S"/OpenItem/*.txt; do rm -f "$O/$(basename "$f")"; done
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
