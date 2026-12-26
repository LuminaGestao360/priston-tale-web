#!/bin/bash
# Drops do nivel 1 ao 200 refeitos por uma regra so (drops.md): cada monstro solta o equipamento do nivel do mapa dele.
# Troca as fichas de monstro da lista arquivos.txt e o MapDrops.txt. Nao toca no server.exe, em contas nem em personagens.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/drops/atualizar.sh -o /root/drops.sh && bash /root/drops.sh
#
# Com alguem jogando ele para sem mudar nada.
#
# Backup em /opt/priston/backup-drops-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
BK=$DIR/backup-drops-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/drops.XXXXXX)
trap 'rm -rf "$T"' EXIT

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# dois pacotes ao mesmo tempo parariam o servidor um do outro no meio da troca
if pgrep -f '^bash /root/(armazem|auras|aventura|bloco|boas|casamento|chama|cidades|companhia|conjuntos|contratos|core|divinos|elos|fimdejogo|fundacao|jornada|loja|mare|masmorras|montarias|mural|nivel|noite|npc-teste|oferenda|ordem|premios|queda|ritmo|telas|titulo|torneio|trajes)\.sh' >/dev/null; then
  echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode este comando de novo."; exit 1
fi

# Quantos estao jogando agora, contados pelo proprio servidor a cada 15 segundos (so numeros, sem nomes)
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
# para sem mudar nada se houver alguem, ou se nao der para saber; "mesmo-assim" passa por cima
ver_jogadores() {
  [ "$1" = mesmo-assim ] && return 0
  local n; n=$(jogando)
  [ "$n" = 0 ] && { echo "Ninguem jogando agora."; return 0; }
  if [ "$n" = "?" ] || [ -z "$n" ]; then echo "PAREI: nao consegui contar quantos estao jogando. Nada mudou. Mande o print desta tela na conversa."
  else echo "PAREI: $n jogando agora (o seu proprio jogo tambem conta). Nada mudou. Rode de novo quando todos sairem."; fi
  exit 1
}
ver_jogadores "$1"

MON=$(ls -d [Gg]ame[Ss]erver/[Mm]onster 2>/dev/null | head -1)
[ -d "$MON" ] || { echo "ERRO: nao achei a pasta dos monstros, nada mudou"; exit 1; }
# um programa antigo nao sabe ler os pesos de 10 milhoes
grep -aqF 'DROP-ESCALA-10M' server.exe || { echo "PAREI: o server.exe daqui e antigo e nao sabe ler estes drops. Nada mudou. Mande o print desta tela na conversa."; exit 1; }

echo "1/4 Baixando as fichas (1 a 2 minutos)..."
curl -fsSL --retry 3 -o "$T/arquivos.txt" $M/tools/drops/arquivos.txt && curl -fsSL --retry 3 -o "$T/MapDrops.txt" "$R/MapDrops.txt" \
  || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
grep -q '^\\oblivion ' "$T/MapDrops.txt" && [ "$(wc -l < "$T/arquivos.txt")" -gt 400 ] || { echo "As listas vieram estranhas, nada mudou"; exit 1; }
mkdir -p "$T/mon"
# cada ficha fica com o nome que ja tem na VPS: maiusculas mudam de um lugar para o outro
python3 -I - "$T" "$MON" "$R" <<'PY' || { echo "ERRO ao montar a lista, nada mudou"; exit 1; }
import os, sys, urllib.parse
t, mon, r = sys.argv[1:]
tem = {n.lower(): n for n in os.listdir(mon)}
with open(t + "/somas", "w") as s, open(t + "/baixar", "w") as b:
    for l in open(t + "/arquivos.txt", encoding="utf-8"):
        soma, f = l.rstrip("\n").split("  ", 1)
        n = f.split("/")[-1]
        d = "%s/mon/%s" % (t, tem.get(n.lower(), n))
        s.write("%s  %s\n" % (soma, d))
        b.write('url = "%s/GameServer/Monster/%s"\noutput = "%s"\n' % (r, urllib.parse.quote(n), d))
PY
curl -fsSL --retry 3 -K "$T/baixar"
b2sum -l 64 --quiet -c "$T/somas" >/dev/null 2>&1 || { echo "ALGUMA FICHA NAO VEIO INTEIRA, nada mudou. Espere 5 minutos e rode de novo."; exit 1; }

ver_jogadores "$1"		# alguem pode ter entrado durante o download
echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK/monstros"
[ -f MapDrops.txt ] && { cp -f MapDrops.txt "$BK"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }
for f in "$T"/mon/*; do n=${f##*/}; [ -f "$MON/$n" ] && { cp -f "$MON/$n" "$BK/monstros"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }; done
parar

echo "3/4 Trocando os arquivos..."
cp -f "$T/MapDrops.txt" "$DIR"/ && cp -f "$T"/mon/* "$MON"/ && TROCOU=1

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if [ "$TROCOU" = 1 ] && religar; then
  echo "PRONTO! Servidor no ar com os drops do nivel 1 ao 200 no lugar certo. Mande o print desta tela na conversa."
  exit 0
fi
echo "NAO DEU CERTO, voltando o anterior..."
parar
for f in "$T"/mon/*; do n=${f##*/}; [ -f "$BK/monstros/$n" ] || rm -f "$MON/$n"; done
cp -f "$BK"/monstros/* "$MON"/
if [ -f "$BK/MapDrops.txt" ]; then cp -f "$BK/MapDrops.txt" "$DIR"/; else rm -f "$DIR/MapDrops.txt"; fi
religar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
exit 1
