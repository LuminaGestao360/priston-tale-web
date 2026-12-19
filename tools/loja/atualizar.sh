#!/bin/bash
# Liga a Loja (gemas, catalogo, compra entregue no Distribuidor) na VPS: server.exe novo + Loja.txt. Ver loja.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/loja/atualizar.sh -o /root/loja.sh && bash /root/loja.sh
#
# So o catalogo (sem trocar o server.exe nem reiniciar):  bash /root/loja.sh catalogo
#
# Faz backup de tudo que muda em /opt/priston/backup-loja-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos. Saldos e registro de compras
# (DataServer/Loja) nunca sao apagados.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-loja-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

curl -fsSL -o /tmp/Loja.txt "$R/Loja.txt" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^Montarias|' /tmp/Loja.txt || { echo "Loja.txt veio estranho, nada mudou"; exit 1; }

if [ "$1" = "catalogo" ]; then
  mkdir -p "$BK"; [ -f Loja.txt ] && cp -f Loja.txt "$BK"/
  cp -f /tmp/Loja.txt Loja.txt
  echo "PRONTO! Catalogo da Loja atualizado (vale na hora, sem reiniciar)."
  exit 0
fi

echo "1/4 Baixando..."
curl -fsSL -o /tmp/l.exe $U/server.exe && curl -fsSL -o /tmp/l.dll $U/SDL2.dll \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
[ -f Loja.txt ] && cp -f Loja.txt "$BK"/
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/l.exe server.exe; cp -f /tmp/l.dll SDL2.dll; cp -f /tmp/Loja.txt Loja.txt

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Loja ligada."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
if [ -f "$BK"/Loja.txt ]; then cp -f "$BK"/Loja.txt "$DIR"/; else rm -f "$DIR"/Loja.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
