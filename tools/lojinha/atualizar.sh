#!/bin/bash
# Lojinha dos jogadores (loja aberta com o dono offline): server.exe novo. Ver lojinha.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/lojinha/atualizar.sh -o /root/lojinha.sh && bash /root/lojinha.sh
#
# Faz backup em /opt/priston/backup-lojinha-<data>. Se o servidor nao abrir a porta 10017 em
# 2 minutos, volta sozinho o programa antigo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
BK=$DIR/backup-lojinha-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }

echo "1/4 Baixando..."
curl -fsSL -o /tmp/t.exe $U/server.exe && curl -fsSL -o /tmp/t.dll $U/SDL2.dll \
  || { echo "FALHOU O DOWNLOAD, nada mudou"; exit 1; }
grep -aq '#PTDAILY|LJ|' /tmp/t.exe || { echo "O programa novo ainda nao ficou pronto, tente em 10 minutos. Nada mudou."; exit 1; }

echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
cp -f server.exe SDL2.dll "$BK"/ || { echo "NAO CONSEGUI FAZER O BACKUP, nada mudou"; exit 1; }
parar

echo "3/4 Trocando o programa..."
mkdir -p DataServer/Lojinhas
cp -f /tmp/t.exe server.exe; cp -f /tmp/t.dll SDL2.dll

printf "4/4 Ligando o servidor (ate 2 minutos) "
systemctl restart priston
for i in $(seq 1 60); do
  if ss -ltn | grep -q ':10017'; then
    echo; echo "PRONTO! Servidor no ar em $((i*2))s. As lojinhas agora ficam abertas com o dono offline."
    exit 0
  fi
  printf "."
  sleep 2
done

echo; echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
