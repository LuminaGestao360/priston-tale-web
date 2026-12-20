#!/bin/bash
# Liga a kit de boas-vindas na VPS: server.exe novo + Boas.txt. Ver boas.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/boas/atualizar.sh -o /root/boas.sh && bash /root/boas.sh
#
# Faz backup de tudo que muda em /opt/priston/backup-boas-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-boas-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /tmp/t.exe $U/server.exe && curl -fsSL -o /tmp/t.dll $U/SDL2.dll && curl -fsSL -o /tmp/Boas.txt "$R/Boas.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^BI' /tmp/Boas.txt || { echo "Boas.txt veio estranho, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
for f in Boas.txt; do [ -f $f ] && cp -f $f "$BK"/; done
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/t.exe server.exe; cp -f /tmp/t.dll SDL2.dll; [ -f Boas.txt ] || cp -f /tmp/Boas.txt Boas.txt

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Kit de boas-vindas ligado."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
if [ ! -f "$BK"/Boas.txt ]; then rm -f "$DIR"/Boas.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
