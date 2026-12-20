#!/bin/bash
# Poe o nome verdadeiro das montarias (Montaria: Cavalo, Lobo...) no servidor.
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/montarias/nomes.sh -o /root/nomes.sh && bash /root/nomes.sh
# Backup em /opt/priston/backup-nomes-<data>. Se a porta 10017 nao abrir em 2 minutos, volta sozinho.
DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server/GameServer/OpenItem
OI=$DIR/GameServer/OpenItem
BK=$DIR/backup-nomes-$(date +%Y%m%d-%H%M%S)
CODES="SP180 SP184 SP187 SP188 SP189 SP190 SP191 SP192 SP193 SP194 SP195 SP196 SP197 SP198"
parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
echo "1/3 Baixando..."
mkdir -p /tmp/nomes
for c in $CODES; do curl -fsSL -o /tmp/nomes/$c.txt "$R/$c.txt" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }; done
echo "2/3 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
for c in $CODES; do [ -f $OI/$c.txt ] && cp -f $OI/$c.txt "$BK"/; done
parar
for c in $CODES; do cp -f /tmp/nomes/$c.txt $OI/$c.txt; done
echo "3/3 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then echo "PRONTO! Servidor no ar em $((i*3))s. Montarias com nome."; exit 0; fi
  sleep 3
done
echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/*.txt "$OI"/
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
