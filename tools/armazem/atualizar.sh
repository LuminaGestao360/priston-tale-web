#!/bin/bash
# Um comando so, um reinicio so: Armazem com 3 abas + Passe do Viajante na Loja + Casamento. Ver armazem.md.
# Substitui o tools/casamento/atualizar.sh: quem rodar este nao precisa rodar aquele (se ja rodou, pode rodar este por cima).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/armazem/atualizar.sh -o /root/armazem.sh && bash /root/armazem.sh
#
# Pode rodar de novo quando quiser. Contas, personagens, armazens e tudo que muda ficam em /opt/priston/backup-armazem-<data>.
# Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
BK=$DIR/backup-armazem-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/armazem.XXXXXX)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
ligar() { systemctl restart priston; for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done; return 1; }
falhou() { echo "$1. Nada mudou."; rm -rf "$T"; exit 1; }

DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1); [ -n "$DS" ] || falhou "Nao achei a pasta DataServer"

echo "1/4 Baixando..."
curl -fsSL -o "$T/server.exe" $U/server.exe && curl -fsSL -o "$T/SDL2.dll" $U/SDL2.dll \
  && curl -fsSL -o "$T/Casamento.txt" $M/%5Bproject%5D/dist/server/Casamento.txt \
  && curl -fsSL -o "$T/Loja.txt" $M/%5Bproject%5D/dist/server/Loja.txt \
  && curl -fsSL -o "$T/Vip.txt" $M/%5Bproject%5D/dist/server/Vip.txt \
  && curl -fsSL -o "$T/npc_teste.py" $M/tools/npc-teste/npc_teste.py \
  && curl -fsSL -o "$T/npc_casamento.py" $M/tools/casamento/npc_casamento.py || falhou "FALHOU O DOWNLOAD"
grep -aq '/casar_aceitar' "$T/server.exe" && grep -aq 'ArmazemDiario' "$T/server.exe" || falhou "O programa novo ainda nao ficou pronto, tente em 10 minutos"
grep -q '^oferenda ' "$T/Casamento.txt" || falhou "Casamento.txt veio estranho"
grep -q 'ABA2' "$T/Loja.txt" || falhou "Loja.txt veio estranho"
# so baixa o casamento.npc e as duas lojas de pocao; os mapas so mudam com o servidor parado
python3 "$T/npc_casamento.py" preparar $DIR || falhou "FALHOU AO BAIXAR O NPC"

echo "2/4 Parando o servidor e copiando contas e personagens para $BK..."
mkdir -p "$BK"
parar
if ! { cp -f server.exe SDL2.dll "$BK"/ && { [ ! -f Loja.txt ] || cp -f Loja.txt "$BK"/; } && { [ ! -f Vip.txt ] || cp -f Vip.txt "$BK"/; } && tar czf "$BK/contas.tgz" "$DS"; }; then
  echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou, religando."; rm -rf "$T"; ligar; exit 1
fi

echo "3/4 Trocando os arquivos..."
if ! python3 "$T/npc_casamento.py" ligar $DIR "$BK/mapas"; then
  python3 "$T/npc_casamento.py" desligar $DIR "$BK/mapas"
  echo "ERRO nos mapas, o programa nao foi trocado. Religando."; rm -rf "$T"; ligar; exit 1
fi
cp -f "$T/server.exe" server.exe; cp -f "$T/SDL2.dll" SDL2.dll
[ -f Casamento.txt ] || cp -f "$T/Casamento.txt" Casamento.txt
# o server.exe novo ja traz os visuais do Passe do Viajante; o Vip.txt so entra se ainda nao existir
[ -f Vip.txt ] || cp -f "$T/Vip.txt" Vip.txt
# visuais so do Passe (Vampiro, Romantico, Black Tie): entram no Vip.txt que ja existe (sem apagar o que voce pos)
# e saem da Loja (um jogador nao compra o que o Passe mostra); precos ja mudados na VPS ficam.
PASSE="CA510 CA512 CA610 CA612 CA518 CA520 CA618 CA620 CA507 CA508 CA607 CA608"
[ -n "$(tail -c1 Vip.txt)" ] && printf '\r\n' >> Vip.txt
for c in $PASSE; do grep -qiE "^traje[[:space:]]+$c([[:space:]]|$)" Vip.txt || printf 'traje %s\r\n' "$c" >> Vip.txt; done
# a Loja so e trocada se ainda nao vende as abas do armazem (precos ja mudados na VPS ficam)
grep -qs 'ABA2' Loja.txt || cp -f "$T/Loja.txt" Loja.txt
for c in CA507 CA508 CA607 CA608 CA509 CA510 CA511 CA512 CA609 CA610 CA611 CA612 CA517 CA518 CA519 CA520 CA617 CA618 CA619 CA620; do
  sed -i "/^Trajes|$c|/d" Loja.txt
done

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if ligar; then rm -rf "$T"; echo "PRONTO! Servidor no ar com o Armazem de 3 abas, o Passe e o Casamento."; exit 0; fi

echo "NAO ABRIU, voltando o anterior..."
parar
python3 "$T/npc_casamento.py" desligar $DIR
cp -f "$BK"/server.exe "$BK"/SDL2.dll "$DIR"/
if [ -f "$BK/Loja.txt" ]; then cp -f "$BK/Loja.txt" Loja.txt; else rm -f Loja.txt; fi
[ -f "$BK/Vip.txt" ] && cp -f "$BK/Vip.txt" Vip.txt
rm -rf "$T"
if ligar; then echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude."
else echo "NAO VOLTOU. Mande um print para o Claude."; fi
exit 1
