#!/bin/bash
# Arruma os NPCs das cidades na VPS (npc-cidades.md): tira os [TESTE], leva o Sacerdote do Templo para a
# ponte de Ricarten e a Ajudante Pria para perto do portao, com a fala dela em portugues (server.exe novo).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/cidades/atualizar.sh -o /root/cidades.sh && bash /root/cidades.sh
#
# Pode rodar de novo quando quiser: se nada mudou, o servidor nao reinicia. O que muda fica copiado em
# /opt/priston/backup-cidades-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -s server.exe ] || { echo "ERRO: nao achei o server.exe, nada mudou"; exit 1; }
if pgrep -f '^bash /root/(noite|conjuntos|trajes|telas|npc-teste|masmorras|casamento|armazem|queda|loja|ordens-npc)\.sh' >/dev/null; then
  echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode de novo."; exit 1
fi
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools
T=$(mktemp -d /tmp/cidades.XXXXXX); trap 'rm -rf "$T"' EXIT
BK=$DIR/backup-cidades-$(date +%Y%m%d-%H%M%S)

parar() { systemctl stop priston; pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
ligar() { systemctl restart priston; for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done; return 1; }
mapas() { find "$DIR" -maxdepth 3 -ipath '*/gameserver/field/*' \( -iname 'village-2.ase.spc' -o -iname 'pilai.ase.spc' \); }

echo "1/3 Baixando e conferindo..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll \
  && curl -fsSL --retry 3 -o "$T/npc_teste.py" $M/npc-teste/npc_teste.py \
  && curl -fsSL --retry 3 -o "$T/npc_casamento.py" $M/casamento/npc_casamento.py \
  && curl -fsSL --retry 3 -o "$T/npc_cidades.py" $M/cidades/npc_cidades.py || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
grep -aq 'de EXP por %d minutos' "$T/server.exe" || { echo "O programa novo ainda nao ficou pronto, nada mudou. Tente em 10 minutos."; exit 1; }

# ensaio numa copia: confere os mapas antes de parar o jogo e ve se ha algo para mudar
mkdir -p "$T/ensaio/GameServer/Field"
mapas | while read -r f; do cp -f "$f" "$T/ensaio/GameServer/Field/"; done
python3 "$T/npc_cidades.py" aplicar "$T/ensaio" "$T/ensaio-antes" || { echo "ERRO nos mapas, nada mudou. Mande um print para o Claude."; exit 1; }
if [ ! -d "$T/ensaio-antes" ] && cmp -s "$T/server.exe" server.exe; then echo "PRONTO! Ja estava tudo no lugar, o servidor nao reiniciou."; exit 0; fi

echo "2/3 Copiando o que muda para $BK..."
DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1); [ -n "$DS" ] || { echo "Nao achei a pasta DataServer. Nada mudou."; exit 1; }
mkdir -p "$BK/mapas" && cp -f server.exe "$BK"/ && { [ ! -f SDL2.dll ] || cp -f SDL2.dll "$BK"/; } || { echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou."; exit 1; }
parar
tar czf "$BK/contas.tgz" "$DS" || { echo "NAO CONSEGUI COPIAR AS CONTAS (disco cheio?). Nada mudou, religando."; ligar; exit 1; }

echo "3/3 Trocando e ligando (ate 2 minutos)..."
if python3 "$T/npc_cidades.py" aplicar "$DIR" "$BK/mapas" >/dev/null; then
  cp -f "$T/server.exe" "$T/SDL2.dll" "$DIR"/
  if ligar; then echo "PRONTO! Servidor no ar com os NPCs no lugar novo."; exit 0; fi
fi
echo "NAO DEU CERTO, voltando o anterior..."
parar
cp -f "$BK"/server.exe "$DIR"/; [ ! -f "$BK/SDL2.dll" ] || cp -f "$BK/SDL2.dll" "$DIR"/
mapas | while read -r f; do [ ! -f "$BK/mapas/$(basename "$f")" ] || cp -f "$BK/mapas/$(basename "$f")" "$f"; done
if ligar; then echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude."
else echo "NAO VOLTOU. Mande um print para o Claude."; fi
exit 1
