#!/bin/bash
# Liga a Oferenda do Santuario e as Lembrancas na VPS: server.exe novo + Oferenda.txt + aba Lembrancas no Loja.txt. Ver oferenda.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/oferenda/atualizar.sh -o /root/oferenda.sh && bash /root/oferenda.sh
#
# Faz backup de tudo que muda em /opt/priston/backup-oferenda-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-oferenda-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /tmp/o.exe $U/server.exe && curl -fsSL -o /tmp/o.dll $U/SDL2.dll && curl -fsSL -o /tmp/Oferenda.txt "$R/Oferenda.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^1 lembrancas' /tmp/Oferenda.txt || { echo "Oferenda.txt veio estranho, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
for f in Oferenda.txt Loja.txt; do [ -f $f ] && cp -f $f "$BK"/; done
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/o.exe server.exe; cp -f /tmp/o.dll SDL2.dll; cp -f /tmp/Oferenda.txt Oferenda.txt
if [ -f Loja.txt ] && ! grep -q '^Lembrancas|' Loja.txt; then
  printf '\n# Aba Lembrancas: pagas com Lembrancas (moeda gratis, ganha cacando: 1 por minuto de caca, ate 480 por dia).\nLembrancas|BI108|60|Teleport Core\nLembrancas|BI179|300|EXP extra por 1 hora\n' >> Loja.txt
fi

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Oferenda e Lembrancas ligadas."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
[ -f "$BK"/Loja.txt ] && cp -f "$BK"/Loja.txt "$DIR"/
if [ -f "$BK"/Oferenda.txt ]; then cp -f "$BK"/Oferenda.txt "$DIR"/; else rm -f "$DIR"/Oferenda.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
