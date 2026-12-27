#!/bin/bash
# Limite de viagens do Atlas por dia e a vantagem do Passe (atlas.md): server.exe e Atlas.txt.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/atlas/atualizar.sh -o /root/atlas.sh && bash /root/atlas.sh
#
# Faz backup do que muda em /opt/priston/backup-atlas-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.
# O Atlas.txt que ja existe fica como esta. Com alguem jogando ele para sem mudar nada.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-atlas-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/atlas.XXXXXX)
TXT=""
[ -f Atlas.txt ] || TXT="Atlas.txt"
# o server.exe e um so para tudo o que entrou na main: as listas que acompanham ele vem junto (Plumas, cromas)
TXT="$TXT Asas.txt Montarias.txt Companhia.txt Oferenda.txt Daily.txt Cacadas.txt Cartas.txt Contratos.txt Jornada.txt Ordem.txt Loja.txt Masmorras.txt KitNivel.txt"
if pgrep -af '^bash /root/[a-z-]+\.sh' | grep -v '/root/atlas\.sh' | grep -q .; then
  echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode este comando de novo."; exit 1
fi

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU ($1), nada mudou."; rm -rf "$T"; exit 1; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}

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

echo "1/3 Baixando..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
certo() { grep -aqF 'ATLAS-LIMITE' "$T/server.exe" 2>/dev/null; }
for i in $(seq 1 30); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  sleep 30; curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe; curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll
done
certo || falhou "o programa novo nao ficou pronto em 15 minutos"
for f in $TXT; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || falhou "$f"; done
grep -q '^pena ' "$T/Asas.txt" && grep -q '^croma 7 ' "$T/Montarias.txt" && grep -q '^limite ' "$T/Masmorras.txt" && grep -q '|PLUMA20|' "$T/Loja.txt" || falhou "a lista veio estranha"

ver_jogadores "$1"		# alguem pode ter entrado durante o download
echo "2/3 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
for f in server.exe SDL2.dll $TXT; do [ -f "$f" ] && { cp -f "$f" "$BK"/ || falhou "copia de seguranca"; }; done
parar
for f in server.exe SDL2.dll $TXT; do cp -f "$T/$f" "$f"; done

echo "3/3 Ligando o servidor (ate 2 minutos)..."
if religar; then echo "PRONTO! O limite do Atlas esta no ar. Mande o print desta tela na conversa e depois aperte Publish no Lovable."; rm -rf "$T"; exit 0; fi
echo "NAO ABRIU, voltando o anterior..."
parar
cp -rf "$BK"/. "$DIR"/
religar && echo "ANTERIOR DE VOLTA. Mande um print para o Claude." || echo "ATENCAO: nao abriu. Mande um print para o Claude."
rm -rf "$T"
