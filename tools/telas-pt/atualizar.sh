#!/bin/bash
# Poe na VPS as 17 telas de carregamento em portugues (data/StartImage/login/Loading).
#
# Na VPS, como root, ANTES do Publish no Lovable (o navegador guarda a imagem que baixar
# primeiro com a lista de arquivos nova):
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/telas-pt/atualizar.sh -o /root/telas.sh && bash /root/telas.sh
#
# Sao so imagens do jogador: o servidor nao reinicia. As antigas ficam em /opt/priston/backup-telas-<data>.

DIR=/opt/priston
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
T=/root/telas-baixadas
[ -d "$DIR/data/StartImage/login/Loading" ] || { echo "ERRO: nao achei a pasta das telas, nada mudou"; exit 1; }
mkdir -p "$T/data/StartImage/login/Loading"; cd "$T" || exit 1

echo "Telas 1/2: baixando (uns 120 MB)..."
curl -fsSL --retry 3 -o lista.txt "$RAW/tools/telas-pt/arquivos.txt" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
export RAW
# so baixa o que falta (rodar de novo continua de onde parou)
b2sum -l 64 -c lista.txt 2>/dev/null | grep -v ': OK$' | sed 's/: FAILED.*$//' \
  | xargs -r -P 6 -I{} curl -fsSL --retry 3 -o {} "$RAW/{}"
b2sum -l 64 -c --quiet lista.txt >/dev/null 2>&1 || { echo "FALTOU ARQUIVO no download, nada mudou. Rode de novo."; exit 1; }

echo "Telas 2/2: trocando..."
BK=$DIR/backup-telas-$(date +%Y%m%d-%H%M%S); mkdir -p "$BK"
cut -c19- lista.txt | while read -r f; do cp -f "$DIR/$f" "$BK"/ 2>/dev/null; done
cp -rf data/. "$DIR/data"/ && chmod -R a+rX "$DIR/data/StartImage/login/Loading"
(cd "$DIR" && b2sum -l 64 -c --quiet "$T/lista.txt") && rm -rf "$T" && echo "PRONTO: telas de carregamento em portugues."
