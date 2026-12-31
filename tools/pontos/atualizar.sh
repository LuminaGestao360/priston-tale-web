#!/bin/bash
# Pontos de caca (cacadas.md): os monstros nascem juntos em pontos vermelhos, laranja e amarelos, marcados no mapa.
# Troca o server.exe e leva junto as listas e os chefes das atualizacoes que ja entraram na main (Cacadas ate o 200).
# Nao toca em contas nem em personagens. Rodar ANTES do Publish no Lovable.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/pontos/atualizar.sh -o /root/pontos.sh && bash /root/pontos.sh
#
# Com alguem jogando, avisa na tela do jogo (15, 10 e 5 segundos antes) e so entao para o servidor.
# Backup em /opt/priston/backup-pontos-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
# as outras listas acompanham o server.exe, que e um so para tudo o que entrou na main
LISTAS="Asas.txt Montarias.txt Companhia.txt Oferenda.txt Daily.txt Cacadas.txt Cartas.txt Contratos.txt Jornada.txt Ordem.txt Loja.txt Masmorras.txt Torre.txt Golpes.txt MonsterLoad.txt"
BK=$DIR/backup-pontos-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/pontos.XXXXXX)
trap 'rm -rf "$T"' EXIT

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# dois pacotes ao mesmo tempo parariam o servidor um do outro no meio da troca
if pgrep -f '^bash /root/(noite|asas|cacadas|lembrancas|conjuntos|trajes|telas|npc-teste|masmorras|loja|fundacao|cidades|contratos|aventura|elos|chama|companhia|drops|montarias)\.sh' >/dev/null; then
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
# o servidor no ar sabe mostrar o aviso? (ele le DataServer/aviso.txt)
sabe_avisar() { grep -aqF 'aviso.txt' "$DIR/server.exe" 2>/dev/null; }
# para sem mudar nada se houver alguem, ou se nao der para saber; "mesmo-assim" passa por cima
ver_jogadores() {
  [ "$1" = mesmo-assim ] && return 0
  sabe_avisar && return 0
  local n; n=$(jogando)
  [ "$n" = 0 ] && { echo "Ninguem jogando agora."; return 0; }
  if [ "$n" = "?" ] || [ -z "$n" ]; then echo "PAREI: nao consegui contar quantos estao jogando. Nada mudou. Mande o print desta tela na conversa."
  else echo "PAREI: $n jogando agora (o seu proprio jogo tambem conta). Nada mudou. O servidor no ar ainda nao sabe avisar: rode de novo quando todos sairem."; fi
  exit 1
}
ver_jogadores "$1"

# Poe o aviso na tela de quem esta jogando e espera 15 segundos
avisar() {
  sabe_avisar || return 0
  [ "$(jogando)" = 0 ] && { echo "Ninguem jogando agora, sem espera."; return 0; }
  local ds s; ds=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)
  echo "Avisando os jogadores (15 segundos)..."
  for s in 15 10 5; do
    printf 'O servidor vai atualizar em %s segundos! Saia do combate. Volte em 2 minutos.\n' $s > "$ds/aviso.tmp" && mv -f "$ds/aviso.tmp" "$ds/aviso.txt"
    sleep 5
  done
  rm -f "$ds/aviso.txt"
}

echo "1/4 Baixando..."
baixar() { curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll; }
certo() { grep -aqF '#PTDAILY|H|C|' "$T/server.exe" && grep -aqF 'CACADAS-MISSOES-2' "$T/server.exe" && grep -aqF 'aviso.txt' "$T/server.exe" && grep -aqF 'andar da torre vencido' "$T/server.exe" && grep -aqF 'asa_comprar_aura' "$T/server.exe" && grep -aqF 'Caiu uma MONTARIA' "$T/server.exe"; }
baixar 2>/dev/null
# o programa e gerado uns 6 minutos depois de cada mudanca
for i in $(seq 1 30); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixar 2>/dev/null
done
certo || { echo "O programa novo nao ficou pronto, nada mudou. Avise na conversa."; exit 1; }
for f in $LISTAS; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || { echo "FALHOU O DOWNLOAD ($f), nada mudou"; exit 1; }; done
grep -q '^pena ' "$T/Asas.txt" && grep -q '^limite ' "$T/Masmorras.txt" && grep -q '|PLUMA20|' "$T/Loja.txt" && grep -q '^plumas ' "$T/Torre.txt" || { echo "A lista veio estranha, nada mudou"; exit 1; }

grep -q '^faixa 5 ' "$T/Cacadas.txt" && grep -qi '^HUNT_176_' "$T/MonsterLoad.txt" || { echo "As listas vieram estranhas, nada mudou"; exit 1; }
# o limite de modelos de monstro: so sobe, nunca baixa o que a VPS ja tem
curl -fsSL --retry 3 -o "$T/MonsterLimit.txt" "$R/MonsterLimit.txt" || { echo "FALHOU O DOWNLOAD (MonsterLimit.txt), nada mudou"; exit 1; }
novo=$(tr -dc 0-9 < "$T/MonsterLimit.txt"); atual=$(tr -dc 0-9 < MonsterLimit.txt 2>/dev/null)
[ "${novo:-0}" -gt "${atual:-0}" ] && LISTAS="$LISTAS MonsterLimit.txt"
# as fichas dos chefes das Cacadas, com o nome que cada uma ja tem na VPS
MON=$(ls -d [Gg]ame[Ss]erver/[Mm]onster 2>/dev/null | head -1)
[ -d "$MON" ] || { echo "ERRO: nao achei a pasta dos monstros, nada mudou"; exit 1; }
mkdir -p "$T/mon"
for n in HUNT_146_VigiadoLimiar.inf HUNT_150_RainhadasCinzas.inf HUNT_172_JuizdoSilencio.inf HUNT_176_GuardiaoAfogado.inf; do
  d=$(find "$MON" -maxdepth 1 -iname "$n" | head -1); d=${d##*/}; [ -n "$d" ] || d=$n
  curl -fsSL --retry 3 -o "$T/mon/$d" "$R/GameServer/Monster/$n" && grep -aq '32000' "$T/mon/$d" \
    || { echo "FALHOU O DOWNLOAD ($n), nada mudou. Rode de novo."; exit 1; }
done

ver_jogadores "$1"		# alguem pode ter entrado durante o download
echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK/monstros"
for f in "$T"/mon/*; do n=${f##*/}; [ -f "$MON/$n" ] && { cp -f "$MON/$n" "$BK/monstros"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }; done
for f in server.exe SDL2.dll $LISTAS; do [ -f $f ] && { cp -f $f "$BK"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }; done
avisar
parar

echo "3/4 Trocando os arquivos..."
for f in server.exe SDL2.dll $LISTAS; do cp -f "$T/$f" "$DIR"/; done
cp -f "$T"/mon/* "$MON"/

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if religar; then
  echo "PRONTO! Servidor no ar com os pontos de caca. Mande o print desta tela na conversa."
  exit 0
fi
echo "NAO ABRIU, voltando o anterior..."
parar
for f in server.exe SDL2.dll $LISTAS; do if [ -f "$BK/$f" ]; then cp -f "$BK/$f" "$DIR"/; else rm -f "$DIR/$f"; fi; done
for f in "$T"/mon/*; do n=${f##*/}; if [ -f "$BK/monstros/$n" ]; then cp -f "$BK/monstros/$n" "$MON"/; else rm -f "$MON/$n"; fi; done
religar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
exit 1
