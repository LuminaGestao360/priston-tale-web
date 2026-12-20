#!/bin/bash
# Atualiza o catalogo da Loja (Loja.txt). Nao reinicia o servidor. Backup em /opt/priston/Loja.txt.antigo-<data>.
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/loja/atualizar.sh -o /root/loja.sh && bash /root/loja.sh
cd /opt/priston || { echo "ERRO: nao achei /opt/priston"; exit 1; }
curl -fsSL -o /tmp/Loja.txt "https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server/Loja.txt" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^Montarias|' /tmp/Loja.txt || { echo "arquivo estranho, nada mudou"; exit 1; }
[ -f Loja.txt ] && cp -f Loja.txt Loja.txt.antigo-$(date +%Y%m%d-%H%M%S)
cp -f /tmp/Loja.txt Loja.txt
echo "PRONTO! Loja atualizada (vale na hora). Itens: $(grep -c '|' Loja.txt)"
