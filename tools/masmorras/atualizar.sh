#!/bin/bash
# Liga as 10 Masmorras (niveis 20 a 200) na VPS: server.exe novo, monstros, pontos de nascimento e modelos. Ver masmorras.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/masmorras/atualizar.sh -o /root/masmorras.sh && bash /root/masmorras.sh
#
# Backup em /opt/priston/backup-masmorras-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
T=$(mktemp -d /tmp/masmorras.XXXXXX)
BK=$DIR/backup-masmorras-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU O DOWNLOAD ($1), nada mudou"; rm -rf "$T"; exit 1; }
# baixa a lista $1 (um caminho por linha) de $2 para a pasta $3, 8 por vez
baixar() { xargs -a "$1" -P 8 -I{} curl -fsSL --retry 3 --create-dirs -o "$3/{}" "$2/{}"; }

echo "1/4 Baixando (uns 100 MB)..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
grep -aq 'PTDAILY|D|J|' "$T/server.exe" && grep -aq 'DROP-ESCALA-10M' "$T/server.exe" && grep -aq 'EXP-TETO-2B' "$T/server.exe" || falhou "o programa novo ainda nao ficou pronto, tente em 10 minutos"
curl -fsSL -o "$T/s.txt" $M/tools/masmorras/arquivos-servidor.txt && curl -fsSL -o "$T/m.txt" $M/tools/masmorras/arquivos-modelos.txt || falhou "listas"
baixar "$T/s.txt" "$R" "$T/srv" || falhou "monstros"
baixar "$T/m.txt" "$M/data" "$T/mod" || falhou "modelos"
grep -q '^masmorra ' "$T/srv/Masmorras.txt" || falhou "Masmorras.txt"

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK/srv"
cp -f server.exe SDL2.dll "$BK"/
[ -f MonsterLoad.txt ] && cp -f MonsterLoad.txt "$BK"/
while read -r f; do [ -f "$f" ] && cp -f --parents "$f" "$BK/srv/"; done < "$T/s.txt"
parar

echo "3/4 Trocando os arquivos..."
cp -f "$T/server.exe" "$T/SDL2.dll" "$DIR"/
cp -rf "$T/srv/." "$DIR"/
cp -rf "$T/mod/." "$DIR"/
[ -d "$DIR/data/char/monster" ] && cp -rf "$T/mod/." "$DIR/data/"
if [ -f MonsterLoad.txt ]; then
  [ -n "$(tail -c1 MonsterLoad.txt)" ] && echo >> MonsterLoad.txt
  sed -n 's#^GameServer/Monster/##p' "$T/s.txt" | while read -r n; do grep -qF "$n" MonsterLoad.txt || printf '%s\r\n' "$n" >> MonsterLoad.txt; done
fi

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. As 10 Masmorras estao ligadas."
    rm -rf "$T"
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
[ -f "$BK/MonsterLoad.txt" ] && cp -f "$BK/MonsterLoad.txt" "$DIR"/
while read -r f; do rm -f "$f"; done < "$T/s.txt"
cp -rf "$BK/srv/." "$DIR"/
rm -rf "$T"
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
