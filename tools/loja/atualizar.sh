#!/bin/bash
# Liga a loja nova na VPS: server.exe novo + Loja.txt (kits, limite diario, presente).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/loja/atualizar.sh -o /root/loja.sh && bash /root/loja.sh
#
# So a lista de itens, sem reiniciar:  bash /root/loja.sh catalogo
#
# Faz backup de tudo que muda em /opt/priston/backup-loja-<data>. Se o servidor nao abrir a
# porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-loja-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

# "catalogo": so a lista da Loja, na hora e sem reiniciar. Os itens dela precisam do pacote da noite (trajes e
# server.exe novos); se ele ainda nao entrou nesta VPS, roda ele, que ja traz a lista.
if [ "$1" = catalogo ]; then
  # dois pacotes ao mesmo tempo parariam o servidor um do outro no meio da troca
  if pgrep -f '^bash /root/(noite|conjuntos|trajes|telas|npc-teste|masmorras)\.sh' >/dev/null; then
    echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode este comando de novo."; exit 1
  fi
  if [ -z "$(find . -maxdepth 4 -ipath '*/gameserver/openitem/ca578.txt' | head -1)" ] || ! grep -aq '/cacada_ensaio' server.exe || ! grep -aq 'CA578' server.exe; then
    echo "Falta o pacote da noite nesta VPS. Instalando ele primeiro (alguns minutos, o jogo reinicia)..."
    curl -fsSL -o /root/noite.sh https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/noite/atualizar.sh || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
    bash /root/noite.sh; exit $?
  fi
  curl -fsSL -o /tmp/Loja.txt "$R/Loja.txt" && grep -q "^Montarias|" /tmp/Loja.txt || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
  mkdir -p "$BK"; [ -f Loja.txt ] && cp -f Loja.txt "$BK"/
  cp -f /tmp/Loja.txt Loja.txt
  echo "PRONTO! Loja com $(grep -c '^[A-Z].*|' Loja.txt) itens, sem reiniciar. Copia da antiga em $BK."
  exit 0
fi

echo "1/4 Baixando..."
curl -fsSL -o /tmp/t.exe $U/server.exe && curl -fsSL -o /tmp/t.dll $U/SDL2.dll && curl -fsSL -o /tmp/Loja.txt "$R/Loja.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q "^Montarias|" /tmp/Loja.txt || { echo "Loja.txt veio estranho, nada mudou"; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
for f in Loja.txt; do [ -f $f ] && cp -f $f "$BK"/; done
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/t.exe server.exe; cp -f /tmp/t.dll SDL2.dll; cp -f /tmp/Loja.txt Loja.txt

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Loja com kits, limite diario e presente ligada."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
if [ ! -f "$BK"/Loja.txt ]; then rm -f "$DIR"/Loja.txt; fi
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
