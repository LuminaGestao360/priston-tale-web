#!/bin/bash
# NPCs de teste que vendem tudo em Ricarten e Pillai (so para o periodo de teste).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/npc-teste/npc-teste.sh -o /root/npc-teste.sh && bash /root/npc-teste.sh ligar
#   bash /root/npc-teste.sh desligar      (tira os NPCs antes da abertura)
#   bash /root/npc-teste.sh atualizar     (itens e server.exe novos, com os NPCs de teste FORA)
#
# "ligar" e "atualizar" tambem atualizam o server.exe para o ultimo da release server64-latest (trazem os itens
# de montaria). Faz backup de tudo que muda em /opt/priston/backup-npcteste-<data>. Se o servidor
# nao abrir a porta 10017 em 2 minutos, volta sozinho os arquivos antigos.

MODO=${1:-ligar}
case "$MODO" in ligar|desligar|atualizar) ;; *) echo "use: bash npc-teste.sh ligar|desligar|atualizar"; exit 1;; esac
MAPAS=$MODO; [ "$MODO" = atualizar ] && MAPAS=desligar

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
B=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/npc-teste
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
BK=$DIR/backup-npcteste-$(date +%Y%m%d-%H%M%S)
PY=/root/npc_teste.py

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o $PY $B/npc_teste.py || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
echo "   Antes:"; python3 $PY estado $DIR | sed "s/^/   /"
NOVOEXE=0
if [ "$MODO" != desligar ]; then
  curl -fsSL -o /tmp/s.exe $U/server.exe && curl -fsSL -o /tmp/s.dll $U/SDL2.dll || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
  cmp -s /tmp/s.exe server.exe || NOVOEXE=1
  python3 $PY preparar $DIR || { echo "FALHOU AO BAIXAR AS LOJAS, nada mudou"; exit 1; }
fi

echo "2/4 Parando o servidor..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
parar

echo "3/4 Mudando os NPCs..."
if ! python3 $PY $MAPAS $DIR "$BK"; then
  echo "ERRO nos mapas, nada foi trocado. Ligando o servidor de novo."
  systemctl restart priston; exit 1
fi
if [ $NOVOEXE = 1 ]; then cp -f /tmp/s.exe server.exe; cp -f /tmp/s.dll SDL2.dll; echo "   server.exe atualizado"; fi

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. NPCs de teste: $MODO"
    sleep 5
    python3 $PY estado $DIR
    echo "--- diagnostico ---"
    for P in $(pgrep -f 'server\.exe'); do echo "processo $P pasta: $(readlink /proc/$P/cwd)"; done
    systemctl cat priston 2>/dev/null | grep -iE 'WorkingDirectory|ExecStart'
    echo "copias dos mapas:"; find /opt /root /home /srv -xdev \( -iname 'village-2.ase.spc' -o -iname 'pilai.ase.spc' \) -not -path '*backup*' -printf '%TY-%Tm-%Td %TH:%TM %s %p\n' 2>/dev/null
    find /opt /root /home /srv -xdev -iname 'missing_models.txt' -exec sh -c 'echo "$1: $(grep -ci teste "$1") linhas TESTE"' _ {} \; 2>/dev/null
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
