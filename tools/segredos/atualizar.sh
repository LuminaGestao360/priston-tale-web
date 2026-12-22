#!/bin/bash
# Liga os Segredos na VPS: server.exe novo, criaturas raras e mercadores escondidos. Ver segredos.md.
# As respostas (Segredos.txt) NAO vem daqui: elas ficam so na VPS. Sem esse arquivo o servidor abre normal, com os segredos desligados.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/segredos/atualizar.sh -o /root/segredos.sh && bash /root/segredos.sh
#
# Pode rodar de novo quando quiser. Contas, personagens e tudo que muda ficam em /opt/priston/backup-segredos-<data>.
# Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
BK=$DIR/backup-segredos-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/segredos.XXXXXX)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
ligar() { systemctl restart priston; for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done; return 1; }
falhou() { echo "$1. Nada mudou."; rm -rf "$T"; exit 1; }
baixar() { curl -fsSL --retry 3 --create-dirs -o "$1" "$2" || falhou "FALHOU O DOWNLOAD ($2)"; }

DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1); G=$(ls -d [Gg]ame[Ss]erver 2>/dev/null | head -1)
[ -n "$DS" ] && [ -n "$G" ] || falhou "Nao achei as pastas do servidor"
MON=$(ls -d "$G"/[Mm]onster 2>/dev/null | head -1); NPC=$(ls -d "$G"/[Nn][Pp][Cc] 2>/dev/null | head -1)
[ -d "$MON" ] && [ -d "$NPC" ] && [ -f MonsterLoad.txt ] || falhou "Nao achei as pastas de monstros e NPCs"

echo "1/4 Baixando..."
baixar "$T/server.exe" $U/server.exe
baixar "$T/SDL2.dll" $U/SDL2.dll
grep -aq '/segredos_dados' "$T/server.exe" || falhou "O programa novo ainda nao ficou pronto, tente em 10 minutos"
for f in RARO_Morif RARO_HopyDourado; do baixar "$T/novo/$MON/$f.inf" "$R/GameServer/Monster/$f.inf"; done
for f in minerio cristal receita sheltom viagem; do baixar "$T/novo/$NPC/segredo-$f.npc" "$R/GameServer/NPC/segredo-$f.npc"; done
# o servidor le de char, a pagina de data/char
for f in hopy.inx hopy.smb hopy.smd Monhobi.bmp; do
  baixar "$T/novo/char/monster/hopz/$f" "$M/data/char/monster/hopz/$f"
  [ -d data/char/monster ] && mkdir -p "$T/novo/data/char/monster/hopz" && cp -f "$T/novo/char/monster/hopz/$f" "$T/novo/data/char/monster/hopz/"
done
chmod -R a+rX "$T/novo"

echo "2/4 Parando o servidor e copiando contas e personagens para $BK..."
mkdir -p "$BK"
parar
if ! { cp -f server.exe SDL2.dll MonsterLoad.txt "$BK"/ && tar czf "$BK/contas.tgz" "$DS"; }; then
  echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou, religando."; rm -rf "$T"; ligar; exit 1
fi

echo "3/4 Trocando os arquivos..."
cp -f "$T/server.exe" "$T/SDL2.dll" "$DIR"/ && cp -rf "$T/novo/." "$DIR"/
[ -n "$(tail -c1 MonsterLoad.txt)" ] && echo >> MonsterLoad.txt
for f in RARO_Morif RARO_HopyDourado; do grep -qF "$f.inf" MonsterLoad.txt || printf '%s\r\n' "$f.inf" >> MonsterLoad.txt; done

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if ligar; then
  rm -rf "$T"
  echo "PRONTO! Servidor no ar."
  [ -s Segredos.txt ] && echo "Os segredos estao ligados." || echo "FALTA o Segredos.txt (as respostas): cole o bloco que o Claude mandou. Ate la os segredos ficam desligados."
  exit 0
fi

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$BK"/MonsterLoad.txt "$DIR"/
rm -rf "$T"
ligar && echo "ANTERIOR DE VOLTA, no ar. Mande um print para o Claude." || echo "O ANTERIOR TAMBEM NAO ABRIU. Mande um print para o Claude agora."
