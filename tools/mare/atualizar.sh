#!/bin/bash
# Liga a Mare do Esquecimento na VPS: server.exe novo + Mare.txt. Ver mare.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/mare/atualizar.sh -o /root/mare.sh && bash /root/mare.sh
#
# Faz backup de tudo que muda em /opt/priston/backup-mare-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-mare-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /tmp/t.exe $U/server.exe && curl -fsSL -o /tmp/t.dll $U/SDL2.dll && curl -fsSL -o /tmp/Mare.txt "$R/Mare.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^hora ' /tmp/Mare.txt || { echo "Mare.txt veio estranho, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
for f in Mare.txt; do [ -f $f ] && cp -f $f "$BK"/; done
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/t.exe server.exe; cp -f /tmp/t.dll SDL2.dll; [ -f Mare.txt ] || cp -f /tmp/Mare.txt Mare.txt

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. A Mare do Esquecimento ligada."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
if [ ! -f "$BK"/Mare.txt ]; then rm -f "$DIR"/Mare.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
