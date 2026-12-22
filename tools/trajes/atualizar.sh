#!/bin/bash
# Poe os trajes novos a venda na VPS: catalogo da Loja, nomes em portugues, itens so visuais e o
# NPC de teste "[TESTE] Trajes Especiais" (as lojas de teste ficam ligadas).
#
# Na VPS, como root (depois do Publish no Lovable, por causa dos nomes):
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/trajes/atualizar.sh -o /root/trajes.sh && bash /root/trajes.sh
#
# O Loja.txt anterior fica em /opt/priston/backup-trajes-<data>. A troca de NPCs e itens, o
# reinicio e a volta automatica se a porta 10017 nao abrir sao do npc-teste.sh.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
SITE=https://eternalpriston.lovable.app/api/public/vps
BK=$DIR/backup-trajes-$(date +%Y%m%d-%H%M%S)

echo "Trajes 1/3: catalogo da Loja..."
curl -fsSL -o /tmp/Loja.txt "$RAW/%5Bproject%5D/dist/server/Loja.txt" && grep -q "^Trajes|CA" /tmp/Loja.txt \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
curl -fsSL -o /root/npc-teste.sh "$RAW/tools/npc-teste/npc-teste.sh" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
mkdir -p "$BK"; [ -f Loja.txt ] && cp -f Loja.txt "$BK"/
cp -f /tmp/Loja.txt Loja.txt

echo "Trajes 2/3: nomes em portugues..."
N=$DIR/traducao-nomes
mkdir -p "$N"
if curl -fsS -o "$N/traduzir.py" $SITE/traduzir-nomes.py && curl -fsS -o "$N/nomes-pt.json" $SITE/nomes-pt.json; then
  (cd "$N" && python3 traduzir.py aplicar "$DIR")
else
  echo "   nomes nao baixaram; segue com os atuais"
fi

echo "Trajes 3/3: itens e NPCs, com reinicio..."
bash /root/npc-teste.sh ligar
