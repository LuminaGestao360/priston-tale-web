#!/bin/bash
# Obra 1, a Fundacao: Forca do Mundo (forca.md), fila de novidades e registro dos jogadores (novidades.md),
# junto com o ritmo novo de EXP (aventura.md) e o beta em 150% (beta.md).
# Troca o server.exe e poe Forca.txt, Cartas.txt, Aventura.txt e Beta.txt: o ritmo novo so fica certo com os tres
# (server.exe, Aventura.txt e Beta.txt) juntos. Nao toca em BetaEstado.txt, BetaTesters.txt nem em DataServer.
# Rodar ANTES do Publish no Lovable.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/fundacao/atualizar.sh -o /root/fundacao.sh && bash /root/fundacao.sh
#
# Onde os jogadores param, a qualquer hora e sem mexer no jogo:  bash /root/fundacao.sh relatorio
#
# Com alguem jogando ele para sem mudar nada.
#
# Backup em /opt/priston/backup-fundacao-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo sozinho.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
R=$M/%5Bproject%5D/dist/server
LISTAS="Forca.txt Cartas.txt Aventura.txt Beta.txt"
BK=$DIR/backup-fundacao-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/fundacao.XXXXXX)
trap 'rm -rf "$T"' EXIT

if [ "$1" = relatorio ]; then
  curl -fsSL --retry 3 -o "$T/relatorio.py" $M/tools/novidades/relatorio.py || { echo "FALHOU O DOWNLOAD"; exit 1; }
  DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)
  python3 -I "$T/relatorio.py" "$DIR/$DS" "${2:-0}"
  exit
fi

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# dois pacotes ao mesmo tempo parariam o servidor um do outro no meio da troca
if pgrep -f '^bash /root/(noite|conjuntos|trajes|telas|npc-teste|masmorras|loja)\.sh' >/dev/null; then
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
certo() { grep -aqF '#PTDAILY|FOR|' "$T/server.exe" && grep -aqF '#PTDAILY|NOV|S|' "$T/server.exe" && grep -aqF 'EXP-NORMAL-1' "$T/server.exe"; }
baixar 2>/dev/null
# o programa e gerado uns 6 minutos depois de cada mudanca
for i in $(seq 1 30); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixar 2>/dev/null
done
certo || { echo "O programa novo nao ficou pronto, nada mudou. Avise na conversa."; exit 1; }
for f in $LISTAS; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || { echo "FALHOU O DOWNLOAD ($f), nada mudou"; exit 1; }; done
grep -q '^teto ' "$T/Forca.txt" && grep -q '^portas ' "$T/Cartas.txt" \
  && grep -q '^normal 300' "$T/Aventura.txt" && grep -q '^exp 150' "$T/Beta.txt" || { echo "As listas vieram estranhas, nada mudou"; exit 1; }

ver_jogadores "$1"		# alguem pode ter entrado durante o download
echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
for f in server.exe SDL2.dll $LISTAS; do [ -f $f ] && { cp -f $f "$BK"/ || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; }; done
parar

echo "3/4 Trocando os arquivos..."
for f in server.exe SDL2.dll $LISTAS; do cp -f "$T/$f" "$DIR"/; done

echo "4/4 Ligando o servidor (ate 2 minutos)..."
if religar; then
  echo "PRONTO! Servidor no ar com a Forca do Mundo, a fila de novidades e a EXP nova (beta em 150%). Mande o print desta tela na conversa."
  exit 0
fi
echo "NAO ABRIU, voltando o anterior..."
parar
cp -f "$BK"/* "$DIR"/
religar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
exit 1
