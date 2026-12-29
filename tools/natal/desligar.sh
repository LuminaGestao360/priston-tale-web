#!/bin/bash
# Tira o visual de Natal da VPS: comenta a linha *ENABLE_CHRISTMAS do server.ini e reinicia o servidor.
# Ricarten e Pillai voltam aos mapas de sempre, sem gorro nos NPCs e monstros, sem neve extra e sem queda do Gorro.
# Nao toca em contas nem em personagens. Os fogos e a contagem do Ano Novo ficam na pagina (festas.md).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/natal/desligar.sh -o /root/natal.sh && bash /root/natal.sh
#
# Com alguem jogando ele para sem mudar nada. Se a porta 10017 nao abrir em 2 minutos, volta sozinho.
# Para ligar o Natal de novo:  bash /root/natal.sh voltar

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -f server.ini ] || { echo "ERRO: nao achei o server.ini, nada mudou"; exit 1; }
BK=$DIR/server.ini.antes-do-natal-$(date +%Y%m%d-%H%M%S)

religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# quantos estao jogando agora, contados pelo proprio servidor a cada 15 segundos (so numeros, sem nomes)
jogando() {
  python3 -I - "$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)/players-online.json" <<'PY'
import json, sys, time
try:
    d = json.load(open(sys.argv[1]))
    print(int(d["online"]) if abs(time.time() - d["at"]) < 120 else "?")
except Exception:
    print("?")
PY
}

ligada() { grep -qiE '^[[:space:]]*\*ENABLE_CHRISTMAS' server.ini; }
case "$1" in
  voltar) ligada && { echo "O Natal ja esta ligado, nada mudou."; exit 0; }
          grep -qiE '^[[:space:]]*//[[:space:]]*\*ENABLE_CHRISTMAS' server.ini || { echo "Nao achei a linha do Natal no server.ini, nada mudou."; exit 1; }
          TROCA='s#^([[:space:]]*)//[[:space:]]*(\*ENABLE_CHRISTMAS)#\1\2#I' ;;
  *)      ligada || { echo "O Natal ja esta desligado no servidor. Nada mudou e nao precisa fazer mais nada."; exit 0; }
          TROCA='s#^([[:space:]]*)(\*ENABLE_CHRISTMAS)#\1//\2#I' ;;
esac

if [ "$1" != mesmo-assim ]; then
  n=$(jogando)
  if [ "$n" != 0 ]; then
    if [ "$n" = "?" ] || [ -z "$n" ]; then echo "PAREI: nao consegui contar quantos estao jogando. Nada mudou. Mande o print desta tela na conversa."
    else echo "PAREI: $n jogando agora (o seu proprio jogo tambem conta). Nada mudou. Rode de novo quando todos sairem."; fi
    exit 1
  fi
fi

cp -p server.ini "$BK" || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }
sed -i -E "$TROCA" server.ini || { cp -p "$BK" server.ini; echo "NAO CONSEGUI TROCAR, nada mudou"; exit 1; }
echo "Reiniciando o servidor (ate 2 minutos)..."
if religar; then
  if ligada; then echo "PRONTO! Servidor no ar com o Natal ligado."; else echo "PRONTO! Servidor no ar sem o visual de Natal."; fi
  exit 0
fi
echo "NAO ABRIU, voltando o anterior..."
cp -p "$BK" server.ini
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
