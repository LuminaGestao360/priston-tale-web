#!/bin/bash
# Liga a Torneio dos Campeoes na VPS: server.exe novo + Torneio.txt + arena (*PK_FIELD 83 = Rival Ground). Ver torneio.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/torneio/atualizar.sh -o /root/torneio.sh && bash /root/torneio.sh
#
# Faz backup de tudo que muda em /opt/priston/backup-torneio-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-torneio-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /tmp/t.exe $U/server.exe && curl -fsSL -o /tmp/t.dll $U/SDL2.dll && curl -fsSL -o /tmp/Torneio.txt "$R/Torneio.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -aq '/torneio_' /tmp/t.exe || { echo "o programa novo ainda nao ficou pronto, tente em 10 minutos; nada mudou"; exit 1; }
grep -q '^final ' /tmp/Torneio.txt || { echo "Torneio.txt veio estranho, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
for f in Torneio.txt server.ini; do [ -f $f ] && cp -f $f "$BK"/; done
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/t.exe server.exe; cp -f /tmp/t.dll SDL2.dll; cp -f /tmp/Torneio.txt Torneio.txt
if [ -f server.ini ]; then
  if grep -qiE '^\*PK_FIELD' server.ini; then sed -i -E 's/^\*PK_FIELD[[:space:]]+[0-9]+/*PK_FIELD 83/I' server.ini; else printf '\r\n*PK_FIELD 83\r\n' >> server.ini; fi
fi

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Torneio dos Campeoes ligado."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
[ -f "$BK"/server.ini ] && cp -f "$BK"/server.ini "$DIR"/
if [ -f "$BK"/Torneio.txt ]; then cp -f "$BK"/Torneio.txt "$DIR"/; else rm -f "$DIR"/Torneio.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
