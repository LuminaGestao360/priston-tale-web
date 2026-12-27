#!/bin/bash
# Limite de viagens do Atlas por dia e a vantagem do Passe (atlas.md): server.exe e Atlas.txt.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/atlas/atualizar.sh -o /root/atlas.sh && bash /root/atlas.sh
#
# Faz backup do que muda em /opt/priston/backup-atlas-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.
# O Atlas.txt que ja existe fica como esta.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-atlas-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/atlas.XXXXXX)
TXT=""
[ -f Atlas.txt ] || TXT="Atlas.txt"

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU ($1), nada mudou."; rm -rf "$T"; exit 1; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}

echo "1/3 Baixando..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
certo() { grep -aqF 'ATLAS-LIMITE' "$T/server.exe" 2>/dev/null; }
for i in $(seq 1 30); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  sleep 30; curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe; curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll
done
certo || falhou "o programa novo nao ficou pronto em 15 minutos"
for f in $TXT; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || falhou "$f"; done

echo "2/3 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
for f in server.exe SDL2.dll $TXT; do [ -f "$f" ] && cp -f --parents "$f" "$BK"/; done
parar
for f in server.exe SDL2.dll $TXT; do cp -f "$T/$f" "$f"; done

echo "3/3 Ligando o servidor (ate 2 minutos)..."
if religar; then echo "PRONTO! O limite do Atlas esta no ar. Agora aperte Publish no Lovable."; rm -rf "$T"; exit 0; fi
echo "NAO ABRIU, voltando o anterior..."
parar
cp -rf "$BK"/. "$DIR"/
religar && echo "ANTERIOR DE VOLTA. Mande um print para o Claude." || echo "ATENCAO: nao abriu. Mande um print para o Claude."
rm -rf "$T"
