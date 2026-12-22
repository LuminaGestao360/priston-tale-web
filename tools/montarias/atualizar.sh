#!/bin/bash
# Liga o conserto das montarias na VPS: efeitos, icones pequenos, server.exe novo e a quest do Cavalo. Ver montarias.md.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/montarias/atualizar.sh -o /root/montarias.sh && bash /root/montarias.sh
#
# Antes de trocar, copia as contas e os personagens (DataServer) e tudo que muda para
# /opt/priston/backup-montarias-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.
#
# Para voltar a versao anterior depois (contas e personagens ficam como estao):
#   bash /root/montarias.sh voltar

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
T=$(mktemp -d /tmp/montarias.XXXXXX)
BK=$DIR/backup-montarias-$(date +%Y%m%d-%H%M%S)

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU O DOWNLOAD ($1), nada mudou"; rm -rf "$T"; exit 1; }

religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# poe de volta o programa e os arquivos da copia $1; o que nao existia antes sai
restaurar() {
  parar
  while read -r f; do rm -f "$DIR/$f"; done < "$1/novos.txt"
  cp -rf "$1/arquivos/." "$DIR"/
}

if [ "$1" = voltar ]; then
  V=$(ls -dt "$DIR"/backup-montarias-*/ 2>/dev/null | while read -r d; do [ -f "$d/completo" ] && echo "$d" && break; done)
  [ -n "$V" ] || { echo "Nao achei copia para voltar, nada mudou"; exit 1; }
  restaurar "$V"
  religar && echo "PRONTO! Voltou a versao de antes ($V)." || echo "NAO ABRIU. Mande um print para o Claude."
  exit
fi

echo "1/4 Baixando..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
grep -aq 'Retire os itens e entregue de novo' "$T/server.exe" || falhou "o programa novo ainda nao ficou pronto, tente em 10 minutos"
curl -fsSL -o "$T/Contratos.txt" $M/%5Bproject%5D/dist/server/Contratos.txt && grep -q '^contrato 206 ' "$T/Contratos.txt" || falhou "Contratos.txt"
curl -fsSL -o "$T/lista.txt" $M/data_manifest.txt || falhou "lista"
grep -E '^(Effect/Particle/Script/Montaria|image/Sinimage/Items/Event/itSP1[89])' "$T/lista.txt" | cut -f1 > "$T/arquivos.txt"
[ "$(wc -l < "$T/arquivos.txt")" -ge 29 ] || falhou "lista incompleta"
xargs -a "$T/arquivos.txt" -P 8 -I{} curl -fsSL --retry 3 --create-dirs -o "$T/data/{}" "$M/data/{}" || falhou "efeitos e icones"

# Auras de Prestigio (auras.md): so se ja estiverem no jogo
curl -fsSL -o "$T/Auras.txt" $M/%5Bproject%5D/dist/server/Auras.txt 2>/dev/null && grep -q '^gm ' "$T/Auras.txt" || rm -f "$T/Auras.txt"

mkdir -p "$T/novo" && mv "$T/server.exe" "$T/SDL2.dll" "$T/Contratos.txt" "$T/data" "$T/novo"/
[ -f "$T/Auras.txt" ] && mv "$T/Auras.txt" "$T/novo"/
chmod -R a+rX "$T/novo/data"

DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)
[ -n "$DS" ] || { echo "ERRO: nao achei a pasta DataServer, nada mudou"; rm -rf "$T"; exit 1; }

echo "2/4 Parando o servidor e copiando contas e personagens para $BK..."
mkdir -p "$BK/arquivos"; : > "$BK/novos.txt"
parar
copiar() {
  tar czf "$BK/contas.tgz" "$DS" || return 1
  while read -r f; do
    if [ -f "$f" ]; then cp -f --parents "$f" "$BK/arquivos"/ || return 1; else echo "$f" >> "$BK/novos.txt"; fi
  done < <(cd "$T/novo" && find . -type f | sed 's#^\./##')
  touch "$BK/completo"
}
if ! copiar; then
  echo "NAO CONSEGUI FAZER A COPIA (disco cheio?). Nada mudou, religando o servidor."
  rm -rf "$T" "$BK"; religar; exit 1
fi

echo "3/4 Trocando os arquivos..."
if ! cp -rf "$T/novo/." "$DIR"/; then
  echo "NAO CONSEGUI TROCAR, voltando o anterior..."
  restaurar "$BK"; rm -rf "$T"; religar; exit 1
fi
rm -rf "$T"

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if religar; then
  echo "PRONTO! Servidor no ar. Montarias e quest do Cavalo ligadas."
  [ ! -f Auras.txt ] || grep -qiE '^[[:space:]]*\*GM_ACCOUNT[[:space:]]+[^[:space:]]' server.ini 2>/dev/null \
    || echo "ATENCAO: falta no server.ini a linha *GM_ACCOUNT <sua conta>. Sem ela a aura de GM nao liga (gm-account.md)."
  echo "Copia de seguranca: $BK. Para voltar: bash /root/montarias.sh voltar"
  exit 0
fi

echo "NAO ABRIU, voltando o anterior..."
restaurar "$BK"
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
