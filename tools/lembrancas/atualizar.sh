#!/bin/bash
# Premios sem item shop de graca, Lembrancas por tempo online e caca, aba Lembrancas da Loja e o conserto dos premios
# que nao chegavam: server.exe novo + as listas de premios. Ver lembrancas.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/lembrancas/atualizar.sh -o /root/lembrancas.sh && bash /root/lembrancas.sh
#
# Faz backup do que muda em /opt/priston/backup-lembrancas-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-lembrancas-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/lemb.XXXXXX)
TXT="Oferenda.txt Daily.txt Cacadas.txt Cartas.txt Contratos.txt Jornada.txt Ordem.txt Loja.txt"

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU ($1), nada mudou."; rm -rf "$T"; exit 1; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}

echo "1/3 Baixando..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
grep -aqF 'carteira %d' "$T/server.exe" || falhou "o programa novo ainda nao ficou pronto, tente em 10 minutos"
for f in $TXT; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || falhou "$f"; done
grep -q '^Lembrancas|BI110|' "$T/Loja.txt" && grep -q '^dia LEMBRANCAS ' "$T/Daily.txt" || falhou "listas estranhas"

echo "2/3 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
for f in server.exe SDL2.dll $TXT; do [ -f "$f" ] && cp -f "$f" "$BK"/; done
parar
for f in server.exe SDL2.dll $TXT; do cp -f "$T/$f" "$f"; done

echo "3/3 Ligando o servidor (ate 2 minutos)..."
if religar; then echo "PRONTO! Premios e Lembrancas no ar."; rm -rf "$T"; exit 0; fi
echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/* "$DIR"/
religar && echo "ANTERIOR DE VOLTA. Mande um print para o Claude." || echo "ATENCAO: nao abriu. Mande um print para o Claude."
rm -rf "$T"
