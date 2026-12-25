#!/bin/bash
# A Cronica do Esquecimento: missoes que se vivem no mapa, os 64 Marcos do Mundo (contratos.md), aging que nao quebra ate o +15,
# Selos de Ouro mais perto, Eternal 200 tres vezes mais comum e os monstros fora da curva (curva.md, drops.md).
# Os chefes dos 12 capitulos avisam o golpe e mudam de fase (Golpes.txt), e os mapas do 80 ao 104 soltam equipamento 80.
# Troca o server.exe, as listas e 81 fichas de monstro (arquivos.txt). Nao toca em contas nem em personagens.
# Rodar ANTES do Publish no Lovable.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/aventura/atualizar.sh -o /root/aventura.sh && bash /root/aventura.sh
#
# Com alguem jogando ele para sem mudar nada.
#
# Backup em /opt/priston/backup-aventura-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
LISTAS="Contratos.txt Marcos.txt Forca.txt Jornada.txt Golpes.txt"
BK=$DIR/backup-aventura-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/aventura.XXXXXX)
trap 'rm -rf "$T"' EXIT

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# dois pacotes ao mesmo tempo parariam o servidor um do outro no meio da troca
if pgrep -f '^bash /root/(noite|conjuntos|trajes|telas|npc-teste|masmorras|loja|fundacao|cidades|contratos)\.sh' >/dev/null; then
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

echo "1/4 Baixando..."
baixar() { curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll; }
certo() { grep -aqF '#PTDAILY|K|WZ|' "$T/server.exe" && grep -aqF 'Eles vem vindo!' "$T/server.exe" && grep -aqF '#PTDAILY|H|G|' "$T/server.exe" && grep -aqF 'EXP-NORMAL-1' "$T/server.exe"; }
baixar 2>/dev/null
# o programa e gerado uns 6 minutos depois de cada mudanca
for i in $(seq 1 30); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixar 2>/dev/null
done
certo || { echo "O programa novo nao ficou pronto, nada mudou. Avise na conversa."; exit 1; }
for f in $LISTAS; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || { echo "FALHOU O DOWNLOAD ($f), nada mudou"; exit 1; }; done
grep -q '^contrato 717 ' "$T/Contratos.txt" && grep -q '| duelo Mutant Rabie = ' "$T/Contratos.txt" && grep -q '^chefe LLDungeon2 ' "$T/Golpes.txt" && grep -q '^marco 64 ' "$T/Marcos.txt" \
  && grep -q '^marcos ' "$T/Forca.txt" && grep -q '^capitulo 12 ' "$T/Jornada.txt" || { echo "As listas vieram estranhas, nada mudou"; exit 1; }
# as fichas dos monstros, conferidas pela soma, com o nome que cada uma ja tem na VPS
MON=$(ls -d [Gg]ame[Ss]erver/[Mm]onster 2>/dev/null | head -1)
[ -d "$MON" ] || { echo "ERRO: nao achei a pasta dos monstros, nada mudou"; exit 1; }
curl -fsSL --retry 3 -o "$T/arquivos.txt" $M/tools/aventura/arquivos.txt || { echo "FALHOU O DOWNLOAD (arquivos.txt), nada mudou"; exit 1; }
mkdir -p "$T/mon"
while read -r soma f; do
  n=${f##*/}
  d=$(find "$MON" -maxdepth 1 -iname "$n" | head -1); d=${d##*/}; [ -n "$d" ] || d=$n
  curl -fsSL --retry 3 -o "$T/mon/$d" "$R/GameServer/Monster/${n// /%20}" && [ "$(b2sum -l 64 "$T/mon/$d" | cut -c1-16)" = "$soma" ] \
    || { echo "FALHOU O DOWNLOAD ($n), nada mudou. Rode de novo."; exit 1; }
done < "$T/arquivos.txt"

ver_jogadores "$1"		# alguem pode ter entrado durante o download
echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK/monstros"
for f in server.exe SDL2.dll $LISTAS; do [ -f $f ] && { cp -f $f "$BK"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }; done
for f in "$T"/mon/*; do n=${f##*/}; [ -f "$MON/$n" ] && { cp -f "$MON/$n" "$BK/monstros"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }; done
parar

echo "3/4 Trocando os arquivos..."
for f in server.exe SDL2.dll $LISTAS; do cp -f "$T/$f" "$DIR"/; done
cp -f "$T"/mon/* "$MON"/

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if religar; then
  echo "PRONTO! Servidor no ar com as missoes novas, os Marcos do Mundo e os monstros ajustados. Mande o print desta tela na conversa."
  exit 0
fi
echo "NAO ABRIU, voltando o anterior..."
parar
for f in server.exe SDL2.dll $LISTAS; do if [ -f "$BK/$f" ]; then cp -f "$BK/$f" "$DIR"/; else rm -f "$DIR/$f"; fi; done
cp -f "$BK"/monstros/* "$MON"/
religar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
exit 1
