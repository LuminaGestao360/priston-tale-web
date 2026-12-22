#!/bin/bash
# Liga o conserto das montarias na VPS: efeitos, icones pequenos, server.exe novo e a quest do Cavalo. Ver montarias.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/montarias/atualizar.sh -o /root/montarias.sh && bash /root/montarias.sh
#
# Backup em /opt/priston/backup-montarias-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
T=$(mktemp -d /tmp/montarias.XXXXXX)
BK=$DIR/backup-montarias-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU O DOWNLOAD ($1), nada mudou"; rm -rf "$T"; exit 1; }

echo "1/4 Baixando..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
grep -aq 'Retire os itens e entregue de novo' "$T/server.exe" || falhou "o programa novo ainda nao ficou pronto, tente em 10 minutos"
curl -fsSL -o "$T/Contratos.txt" $M/%5Bproject%5D/dist/server/Contratos.txt && grep -q '^contrato 206 ' "$T/Contratos.txt" || falhou "Contratos.txt"
curl -fsSL -o "$T/lista.txt" $M/data_manifest.txt || falhou "lista"
grep -E '^(Effect/Particle/Script/Montaria|image/Sinimage/Items/Event/itSP1[89])' "$T/lista.txt" | cut -f1 > "$T/arquivos.txt"
[ "$(wc -l < "$T/arquivos.txt")" -ge 29 ] || falhou "lista incompleta"
xargs -a "$T/arquivos.txt" -P 8 -I{} curl -fsSL --retry 3 --create-dirs -o "$T/data/{}" "$M/data/{}" || falhou "efeitos e icones"

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/
[ -f Contratos.txt ] && cp -f Contratos.txt "$BK"/
while read -r f; do [ -f "data/$f" ] && cp -f --parents "data/$f" "$BK"/; done < "$T/arquivos.txt"
parar

echo "3/4 Trocando os arquivos..."
cp -f "$T/server.exe" "$T/SDL2.dll" "$T/Contratos.txt" "$DIR"/
cp -rf "$T/data/." "$DIR/data/"
while read -r f; do chmod a+r "data/$f"; done < "$T/arquivos.txt"
rm -rf "$T"

echo "4/4 Ligando o servidor (ate 2 minutos)..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then
    echo "PRONTO! Servidor no ar em $((i*3))s. Montarias e quest do Cavalo ligadas."
    exit 0
  fi
  sleep 3
done

echo "NAO ABRIU, voltando o anterior..."
parar
cp -rf "$BK"/. "$DIR"/
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
