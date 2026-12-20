#!/bin/bash
# Atualiza os premios (calendario da Oferenda, baus das missoes diarias e Caixa dos Campeoes). Nao reinicia o servidor:
# os tres arquivos sao lidos na hora. Backup em /opt/priston/backup-premios-<data>.
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/premios/atualizar.sh -o /root/premios.sh && bash /root/premios.sh
DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-premios-$(date +%Y%m%d-%H%M%S)
mkdir -p "$BK"
curl -fsSL -o /tmp/Oferenda.txt $R/Oferenda.txt && curl -fsSL -o /tmp/Daily.txt $R/Daily.txt \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^1 ' /tmp/Oferenda.txt && grep -q '^dia ' /tmp/Daily.txt || { echo "arquivos vieram estranhos, nada mudou"; exit 1; }
for f in Oferenda.txt Daily.txt Torneio.txt; do [ -f $f ] && cp -f $f "$BK"/; done
cp -f /tmp/Oferenda.txt Oferenda.txt
cp -f /tmp/Daily.txt Daily.txt
if [ -f Torneio.txt ]; then
  sed -i '/^caixa /d' Torneio.txt
  printf 'caixa BI143\r\n' >> Torneio.txt
fi
echo "PRONTO! Premios atualizados (sem reiniciar). Conferindo:"
grep -E '^(5|6|7) ' Oferenda.txt | tr -d '\r' | sed 's/^/  Oferenda: /'
grep -E '^mes ' Daily.txt | tr -d '\r' | sed 's/^/  Daily: /'
grep -E '^caixa' Torneio.txt | tr -d '\r' | sed 's/^/  Torneio: /'
