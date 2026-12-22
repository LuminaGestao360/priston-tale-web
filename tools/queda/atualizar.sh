#!/bin/bash
# Troca so o server.exe da VPS pelo que conserta a queda durante a caca (exp-conferencia.md).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/queda/atualizar.sh -o /root/queda.sh && bash /root/queda.sh
#
# O anterior fica em /opt/priston/backup-queda-<data>. Se a porta 10017 nao abrir em 2 minutos, volta sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -s server.exe ] || { echo "ERRO: nao achei o server.exe, nada mudou"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
T=$(mktemp -d /tmp/queda.XXXXXX); trap 'rm -rf "$T"' EXIT
BK=$DIR/backup-queda-$(date +%Y%m%d-%H%M%S)

parar() { systemctl stop priston; pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
ligar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && { echo; return 0; }; printf .; sleep 3; done
  echo
  return 1
}

if grep -aq 'PACOTES-3000' server.exe && ss -ltn | grep -q ':10017'; then echo "JA ESTA PRONTO, a correcao ja esta no ar. Nao precisa rodar de novo."; exit 0; fi

echo "1/2 Baixando o servidor novo..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll \
  || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
grep -aq 'EXP-CONTA-64' "$T/server.exe" && grep -aq 'PACOTES-3000' "$T/server.exe" || { echo "O programa novo ainda nao ficou pronto, nada mudou. Tente em 10 minutos."; exit 1; }

echo "2/2 Trocando e ligando (ate 2 minutos)..."
mkdir -p "$BK" && cp -f server.exe "$BK"/ || { echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou."; exit 1; }
[ ! -f SDL2.dll ] || cp -f SDL2.dll "$BK"/
parar
cp -f "$T/server.exe" "$T/SDL2.dll" "$DIR"/
if ligar; then echo "PRONTO! Servidor no ar com a correcao da queda. Pode cacar."; exit 0; fi
echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/* "$DIR"/
ligar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
exit 1
