#!/bin/bash
# Poe (ou tira) o "Mestre das Ordens" em Ricarten e Pillai. Ver ordem.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/ordem/npc.sh -o /root/ordem-npc.sh && bash /root/ordem-npc.sh ligar
#   bash /root/ordem-npc.sh desligar
#
# Atualiza tambem o server.exe. Backup em /opt/priston/backup-ordemnpc-<data>. Se a porta 10017
# nao abrir em 2 minutos, volta sozinho tudo.
MODO=${1:-ligar}
case "$MODO" in ligar|desligar) ;; *) echo "use: bash ordem-npc.sh ligar|desligar"; exit 1;; esac
DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
B=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
BK=$DIR/backup-ordemnpc-$(date +%Y%m%d-%H%M%S)
PY=/root/npc_ordem.py

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /root/npc_teste.py $B/npc-teste/npc_teste.py && curl -fsSL -o $PY $B/ordem/npc_ordem.py \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
NOVOEXE=0
if [ "$MODO" = ligar ]; then
  curl -fsSL -o /tmp/s.exe $U/server.exe && curl -fsSL -o /tmp/s.dll $U/SDL2.dll && curl -fsSL -o /tmp/Ordem.txt https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server/Ordem.txt \
    || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
  cmp -s /tmp/s.exe server.exe || NOVOEXE=1
  [ -f Ordem.txt ] || cp -f /tmp/Ordem.txt Ordem.txt
  python3 $PY preparar $DIR || { echo "FALHOU AO BAIXAR O NPC, nada mudou"; exit 1; }
fi

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
parar

echo "3/4 Mudando os NPCs..."
if ! python3 $PY $MODO $DIR "$BK"; then
  echo "ERRO nos mapas, nada foi trocado. Ligando o servidor de novo."
  systemctl restart priston; exit 1
fi
if [ $NOVOEXE = 1 ]; then cp -f /tmp/s.exe server.exe; cp -f /tmp/s.dll SDL2.dll; echo "   server.exe atualizado"; fi

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Mestre das Ordens: $MODO"
    python3 $PY estado $DIR
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
F=$(ls -d "$DIR"/[Gg]ame[Ss]erver/[Ff]ield 2>/dev/null | head -1)
for s in "$BK"/*.spc; do [ -f "$s" ] && cp -f "$s" "$F"/; done
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
