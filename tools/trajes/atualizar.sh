#!/bin/bash
# Poe os trajes novos a venda na VPS: catalogo da Loja, nomes em portugues, itens so visuais e o
# NPC de teste "[TESTE] Trajes Especiais" (as lojas de teste ficam ligadas).
#
# Traz tambem os modelos, texturas, icones e itens de tools/trajes/novos.py (dez visuais) e anime.py (cinco estilo anime).
# Se os conjuntos 150-200 ainda nao estao na VPS, rode antes o tools/conjuntos/atualizar.sh: o
# server.exe e um so para os dois.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/trajes/atualizar.sh -o /root/trajes.sh && bash /root/trajes.sh
#
# O Loja.txt anterior fica em /opt/priston/backup-trajes-<data>. A troca de NPCs e itens, o
# reinicio e a volta automatica se a porta 10017 nao abrir sao do npc-teste.sh.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
SITE=https://eternalpriston.lovable.app/api/public/vps
BK=$DIR/backup-trajes-$(date +%Y%m%d-%H%M%S)

echo "Trajes 1/4: modelos, imagens e itens novos (ate 60 MB)..."
G=$(ls -d "$DIR"/[Gg]ame[Ss]erver | head -1); O=$(ls -d "$G"/[Oo]pen[Ii]tem | head -1); N=$(ls -d "$O"/[Nn]ame | head -1)
[ -d "$DIR/data/char/tmABCD" ] && [ -d "$O" ] && [ -d "$N" ] || { echo "ERRO: nao achei as pastas do jogo, nada mudou"; exit 1; }
export RAW T=/root/trajes-baixados; mkdir -p $T
curl -fsSL "$RAW/tools/trajes/arquivos-{novos,anime}.txt" > $T/lista.txt || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
baixar() { mkdir -p "$T/$(dirname "$1")"; u=${1//\[/%5B}; curl -fsSL --retry 3 -o "$T/$1" "$RAW/${u//\]/%5D}"; }
export -f baixar
cd $T
# aproveita o que ja esta certo no servidor
sed -n 's/^[0-9a-f]*  data\///p' lista.txt | while read -r f; do
  [ -f "$T/data/$f" ] || { [ -f "$DIR/data/$f" ] && mkdir -p "$T/data/$(dirname "$f")" && cp -f "$DIR/data/$f" "$T/data/$f"; }
done
# so baixa o que falta (rodar de novo continua de onde parou)
b2sum -l 64 -c lista.txt 2>/dev/null | grep -v ': OK$' | sed 's/: FAILED.*$//' | tr '\n' '\0' | xargs -0 -r -P 8 -I{} bash -c 'baixar "$1"' _ {}
b2sum -l 64 -c --quiet lista.txt >/dev/null 2>&1 || { echo "FALTOU ARQUIVO no download, nada mudou. Rode de novo."; exit 1; }
cd "$DIR"

echo "Trajes 2/4: catalogo da Loja..."
curl -fsSL -o /tmp/Loja.txt "$RAW/%5Bproject%5D/dist/server/Loja.txt" && grep -q "^Trajes|CA" /tmp/Loja.txt \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
curl -fsSL -o /root/npc-teste.sh "$RAW/tools/npc-teste/npc-teste.sh" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
mkdir -p "$BK"; [ -f Loja.txt ] && cp -f Loja.txt "$BK"/
cp -f /tmp/Loja.txt Loja.txt
for f in as_hanbok01 as_hanbok02 sh_hanbok01 sh_hanbok02; do cp -f "$DIR/data/char/tmABCD/$f.tga" "$BK"/ 2>/dev/null; done
cp -rf $T/data/. "$DIR/data"/
S="$T/[project]/dist/server/GameServer/OpenItem"
cp -f "$S"/*.txt "$O"/; cp -f "$S"/name/* "$N"/
chmod -R a+rX "$DIR/data/char/tmABCD" "$DIR/data/image/Sinimage/Items"
rm -rf $T

echo "Trajes 3/4: nomes em portugues..."
P=$DIR/traducao-nomes
mkdir -p "$P"
if curl -fsS -o "$P/traduzir.py" $SITE/traduzir-nomes.py && curl -fsS -o "$P/nomes-pt.json" $SITE/nomes-pt.json; then
  # nomes dos trajes estilo anime: valem mesmo antes do Publish
  curl -fsS -o "$P/anime.json" "$RAW/tools/trajes/nomes-anime.json" && python3 - "$P" <<'PY'
import json, sys
p = sys.argv[1] + '/nomes-pt.json'
d = json.load(open(p, encoding='utf8'))
d['items'].update(json.load(open(sys.argv[1] + '/anime.json', encoding='utf8')))
json.dump(d, open(p, 'w', encoding='utf8'), ensure_ascii=False)
PY
  (cd "$P" && python3 traduzir.py aplicar "$DIR")
else
  echo "   nomes nao baixaram; segue com os atuais"
fi

echo "Trajes 4/4: itens e NPCs, com reinicio..."
bash /root/npc-teste.sh ligar
