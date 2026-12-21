#!/bin/bash
# Liga os Contratos dos NPCs na VPS: server.exe novo + Contratos.txt + 9 NPCs com janela. Ver contratos.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/contratos/atualizar.sh -o /root/contratos.sh && bash /root/contratos.sh
#
# Backup em /opt/priston/backup-contratos-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-contratos-$(date +%Y%m%d-%H%M%S)
NPCS="T_Messenger.NPC M_Messenger.NPC Hunter.NPC Fraud.npc Celina.NPC Soul.NPC Skadi.NPC Jin.NPC SHunter.NPC"

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
mkdir -p /tmp/ct && rm -f /tmp/ct/*
curl -fsSL -o /tmp/t.exe $U/server.exe && curl -fsSL -o /tmp/t.dll $U/SDL2.dll && curl -fsSL -o /tmp/ct/Contratos.txt "$R/Contratos.txt" || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -q '^contrato ' /tmp/ct/Contratos.txt || { echo "Contratos.txt veio estranho, nada mudou"; exit 1; }
for n in $NPCS; do curl -fsSL -o "/tmp/ct/$n" "$R/GameServer/NPC/$n" || { echo "FALHOU $n, nada mudou"; exit 1; }; done

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK/NPC"
cp -f server.exe SDL2.dll "$BK"/
[ -f Contratos.txt ] && cp -f Contratos.txt "$BK"/
for n in $NPCS; do [ -f GameServer/NPC/$n ] && cp -f GameServer/NPC/$n "$BK/NPC/"; done
parar

echo "3/4 Trocando os arquivos..."
cp -f /tmp/t.exe server.exe; cp -f /tmp/t.dll SDL2.dll
cp -f /tmp/ct/Contratos.txt Contratos.txt
for n in $NPCS; do cp -f "/tmp/ct/$n" GameServer/NPC/$n; done

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Contratos dos NPCs ligados."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
for n in $NPCS; do [ -f "$BK/NPC/$n" ] && cp -f "$BK/NPC/$n" GameServer/NPC/$n; done
[ -f "$BK"/Contratos.txt ] || rm -f "$DIR"/Contratos.txt
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
