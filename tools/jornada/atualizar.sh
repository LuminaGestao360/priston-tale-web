#!/bin/bash
# Liga a Jornada (capitulos com selos por mapa) na VPS: server.exe novo + Jornada.txt. Ver jornada.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/jornada/atualizar.sh -o /root/jornada.sh && bash /root/jornada.sh
#
# Faz backup de tudo que muda em /opt/priston/backup-jornada-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-jornada-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /tmp/j.exe $U/server.exe && curl -fsSL -o /tmp/j.dll $U/SDL2.dll && curl -fsSL -o /tmp/Jornada.txt "$R/Jornada.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -aq 'LEMBRANCAS' /tmp/j.exe || { echo "O programa novo ainda nao ficou pronto, nada mudou. Tente em 10 minutos"; exit 1; }
grep -q '^capitulo ' /tmp/Jornada.txt || { echo "Jornada.txt veio estranho, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
[ -f Jornada.txt ] && cp -f Jornada.txt "$BK"/
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/j.exe server.exe; cp -f /tmp/j.dll SDL2.dll; cp -f /tmp/Jornada.txt Jornada.txt

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Jornada ligada."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
if [ -f "$BK"/Jornada.txt ]; then cp -f "$BK"/Jornada.txt "$DIR"/; else rm -f "$DIR"/Jornada.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
