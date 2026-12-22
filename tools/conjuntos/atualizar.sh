#!/bin/bash
# Liga na VPS os conjuntos do nivel 150 a 200 e os mapas dificeis do Novo Jogo+: imagens e modelos,
# itens, monstros (com as taxas de drop do nivel 100 ao 200, drops.md), onde nascem, listas de mapas e server.exe novo (com o Aging e o Mix dos conjuntos).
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
O=$(ls -d "$G"/[Oo]pen[Ii]tem | head -1); N=$(ls -d "$O"/[Nn]ame | head -1); M=$(ls -d "$G"/[Mm]onster | head -1); F=$(ls -d "$G"/[Ff]ield | head -1)
[ -d "$O" ] && [ -d "$N" ] && [ -d "$M" ] && [ -d "$F" ] || { echo "ERRO: nao achei as pastas do servidor"; exit 1; }
export R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
export T=/root/conjuntos-baixados; mkdir -p $T
BK=$DIR/backup-conjuntos-$(date +%Y%m%d-%H%M%S)
parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

L="StageSkip.txt MonsterLimit.txt MonsterLoad.txt Masmorras.txt"
echo "1/4 Baixando (de 110 a 180 MB, 1 a 4 minutos)..."
curl -fsSL -o $T/lista.txt $R/tools/conjuntos/arquivos.txt && curl -fsSL -o $T/t.exe $U/server.exe && curl -fsSL -o $T/t.dll $U/SDL2.dll \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -aq 'DROP-ESCALA-10M' $T/t.exe && grep -aq 'EXP-TETO-2B' $T/t.exe && grep -aq 'CURVA-80-119' $T/t.exe || { echo "O programa novo ainda nao ficou pronto, nada mudou. Rode de novo em 10 minutos."; exit 1; }
for f in $L; do curl -fsSL -o $T/$f $R/%5Bproject%5D/dist/server/$f || { echo "FALHOU O DOWNLOAD de $f, nada mudou"; exit 1; }; done
baixar() {
  mkdir -p "$T/$(dirname "$1")"
  u=${1//\[/%5B}; u=${u//\]/%5D}; u=${u// /%20}
  curl -fsSL --retry 3 -o "$T/$1" "$R/$u"
}
export -f baixar
cd $T
# os mapas ja costumam estar no servidor: aproveita os que estao iguais em vez de baixar
sed -n 's/^[0-9a-f]*  data\/\(Field\/old\/.*\)$/\1/p' lista.txt | while read -r f; do
  [ -f "$T/data/$f" ] || { [ -f "$D/$f" ] && mkdir -p "$T/data/$(dirname "$f")" && cp -f "$D/$f" "$T/data/$f"; }
done
# so baixa o que ainda nao esta certo na pasta (rodar de novo continua de onde parou)
b2sum -l 64 -c lista.txt 2>/dev/null | grep -v ': OK$' | sed 's/: FAILED.*$//' | tr '\n' '\0' | xargs -0 -r -P 8 -I{} bash -c 'baixar "$1"' _ {}
b2sum -l 64 -c --quiet lista.txt >/dev/null 2>&1 || { echo "FALTOU ARQUIVO no download, nada mudou. Rode de novo."; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
cd "$DIR"; mkdir -p "$BK/Monster" "$BK/Field"
cp -f server.exe SDL2.dll "$BK"/
S="$T/[project]/dist/server/GameServer"
# no Linux 130_draxos.inf e 130_Draxos.inf sao dois arquivos: usa o nome que ja existe no servidor
for f in "$S"/Monster/*.inf; do b=$(basename "$f"); v=$(find "$M" -maxdepth 1 -iname "${b//[\[\]]/?}" -printf '%f\n' | head -1); [ -n "$v" ] && [ "$v" != "$b" ] && mv -f "$f" "$S/Monster/$v"; [ -n "$v" ] && cp -f "$M/$v" "$BK/Monster/"; done
for f in "$S"/Field/*; do b=$(basename "$f"); [ -f "$F/$b" ] && cp -f "$F/$b" "$BK/Field/"; done
for f in $L; do [ -f "$f" ] && cp -f "$f" "$BK/"; done
parar

echo "3/4 Trocando os arquivos..."
cp -rf $T/data/. "$D"/
cp -f "$S"/OpenItem/*.txt "$O"/; cp -f "$S"/OpenItem/name/* "$N"/; cp -f "$S"/Monster/*.* "$M"/
cp -f "$S"/Field/* "$F"/; for f in $L; do cp -f $T/$f "$DIR"/$f; done
chmod -R a+rX "$D/image/Sinimage/Items" "$D/char/tmABCD" "$D/image/Sinimage/help" "$D/image/Sinimage/shopall" "$D/Field/old"
cp -f $T/t.exe server.exe; cp -f $T/t.dll SDL2.dll

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    rm -rf $T
    echo "PRONTO! Servidor no ar em $((i*3))s. Conjuntos do nivel 150 a 200 e mapas do Novo Jogo+ ligados, taxas de drop novas."
    exit 0
  fi
  sleep 3
done
echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/; rm -f "$M"/NJ_*.inf; cp -f "$BK"/Monster/*.* "$M"/ 2>/dev/null
cp -f "$BK"/Field/* "$F"/ 2>/dev/null
for f in $L; do rm -f "$DIR/$f"; [ -f "$BK/$f" ] && cp -f "$BK/$f" "$DIR/$f"; done
for f in "$S"/OpenItem/*.txt; do rm -f "$O/$(basename "$f")"; done
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
