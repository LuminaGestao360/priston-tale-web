#!/bin/bash
# Servidor pronto para testar do zero (fixedevents.md, beta.md): tira a EXP fixa, liga a Hora da EXP (12h as 13h e 20h as
# 21h de Brasilia), traz tudo o que ja entrou na main e confere se cada sistema tem o seu arquivo.
# Quem troca o server.exe, copia, grava os personagens e volta sozinho e o tools/cidades/atualizar.sh.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/testes/atualizar.sh -o /root/testes.sh && bash /root/testes.sh
#
# Com alguem jogando ele para sem mudar nada. Pode rodar de novo quando quiser. Nao mexe em contas nem personagens, nem
# desliga o resto do evento do beta (isso e no Painel GM > Eventos).

DIR=${DIR:-/opt/priston}
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
[ -s server.ini ] || { echo "ERRO: nao achei o server.ini, nada mudou"; exit 1; }
if pgrep -af '^bash /root/[a-z-]+\.sh' | grep -v '/root/testes\.sh' | grep -q .; then
  echo "Outra atualizacao ainda esta rodando nesta VPS. Nada mudou. Espere ela terminar e rode de novo."; exit 1
fi
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
S=$R/%5Bproject%5D/dist/server
T=$(mktemp -d /tmp/testes.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
# listas que o tools/cidades nao leva: entram so se faltarem, as que ja existem ficam como estao
LISTAS="Atlas.txt Boas.txt Casamento.txt Divino.txt Golpes.txt MapDrops.txt Marcos.txt Mare.txt Torneio.txt TrajesDrop.txt Vip.txt"
EXPUP='^[[:space:]]*\*EVENT_EXPUP'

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
ver_jogadores() {
  local n; n=$(jogando)
  [ "$n" = 0 ] && { echo "Ninguem jogando agora."; return 0; }
  if [ "$n" = "?" ] || [ -z "$n" ]; then echo "PAREI: nao consegui contar quantos estao jogando. Nada mudou. Mande o print desta tela na conversa."
  else echo "PAREI: $n jogando agora (o seu proprio jogo tambem conta). Nada mudou. Rode de novo quando todos sairem."; fi
  exit 1
}
ver_jogadores

echo "Conferindo se o programa novo esta pronto..."
curl -fsSL --retry 3 -o "$T/arquivos.txt" $R/tools/cidades/arquivos.txt && curl -fsSL --retry 3 -o "$T/cidades.sh" $R/tools/cidades/atualizar.sh \
  && curl -fsSL --retry 3 -o "$T/Beta.txt" "$S/Beta.txt" || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
sed -n 's/^marca //p' "$T/arquivos.txt" > "$T/marcas.txt"
grep -qxF EVENTO-UP-2 "$T/marcas.txt" && grep -q '^exp 100' "$T/Beta.txt" || { echo "A lista veio antiga, nada mudou. Rode de novo em 5 minutos."; exit 1; }
baixar() { curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe; }
certo() { local t; [ -s "$T/server.exe" ] || return 1; while read -r t; do grep -aqF -- "$t" "$T/server.exe" || return 1; done < "$T/marcas.txt"; }
baixar 2>/dev/null
for i in $(seq 1 40); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixar 2>/dev/null
done
certo || { echo "O programa novo nao ficou pronto, nada mudou. Avise na conversa."; exit 1; }
FALTAM=""
for f in $LISTAS; do
  [ -n "$(find . -maxdepth 1 -iname "$f" -print -quit)" ] && continue
  curl -fsSL --retry 3 -o "$T/$f" "$S/$f" && [ -s "$T/$f" ] || { echo "FALHOU O DOWNLOAD de $f, nada mudou. Rode de novo."; exit 1; }
  FALTAM="$FALTAM $f"
done

ver_jogadores		# alguem pode ter entrado durante a espera
INI=$DIR/server.ini.antes-dos-testes-$(date +%Y%m%d-%H%M%S)
cp -p server.ini "$INI" || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }
desfaz() { cp -p "$INI" server.ini; for f in $FALTAM; do rm -f "$f"; done; }
EXTRA=nao; grep -qiE "$EXPUP" server.ini && EXTRA=sim
sed -i -E "s#$EXPUP#//&#I" server.ini || { desfaz; echo "NAO CONSEGUI MUDAR O server.ini, nada mudou"; exit 1; }
# a arena do Torneio, como no tools/torneio/atualizar.sh
MUDOU=$EXTRA; ARENA=ligada
grep -qiE '^[[:space:]]*\*PK_FIELD[[:space:]]' server.ini || { printf '\r\n*PK_FIELD 83\r\n' >> server.ini; MUDOU=sim; ARENA='ligada agora'; }
for f in $FALTAM; do cp "$T/$f" "$f" && chmod 644 "$f" || { desfaz; echo "NAO CONSEGUI COPIAR $f, nada mudou"; exit 1; }; done
ANTES=$(pgrep -f 'server\.exe' | sort | tr '\n' ' ')
bash "$T/cidades.sh" || { desfaz; echo "O bloco NAO entrou. Mande o print desta tela na conversa."; exit 1; }
# o server.ini so e lido ao ligar: se o de cima nao precisou reiniciar, reinicia aqui
if [ "$MUDOU" = sim ] && [ "$ANTES" = "$(pgrep -f 'server\.exe' | sort | tr '\n' ' ')" ]; then
  ver_jogadores; systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && break; sleep 3; done
  ss -ltn | grep -q ':10017' || { echo "NAO ABRIU. Mande o print desta tela na conversa."; exit 1; }
fi

tem() { grep -qiE "^[[:space:]]*\*$1([[:space:]]|\$)" server.ini && echo "$2" || echo "$3"; }
echo
echo "===== CONFERENCIA ====="
echo "Relogio da VPS: $(date '+%d/%m %H:%M %z')   Brasilia: $(TZ=UTC+3 date '+%d/%m %H:%M')"
[ "$(date +%z)" = -0300 ] || echo "  ATENCAO: o relogio nao esta em Brasilia. A Hora da EXP sai certa, mas Mare, Torneio e Cacadas saem em outra hora."
echo "EXP fixa do beta: $(grep -a '^exp ' Beta.txt | tr -d '\r') (100 = nenhuma)"
echo "EXP fixa no server.ini: $([ "$EXTRA" = sim ] && echo 'estava ligada, desliguei' || echo 'nenhuma')"
echo "Hora da EXP: $(grep -aqF EVENTO-UP-2 server.exe && echo 'todo dia, 12h as 13h e 20h as 21h, +50%' || echo 'NAO ENTROU')"
echo "Resto do beta (drop, gemas, ouro): $([ -f BetaEstado.txt ] && { grep -q '^1' BetaEstado.txt && echo ligado || echo encerrado; } || { grep -q '^ligado 1' Beta.txt && echo ligado || echo encerrado; })"
echo "Listas que faltavam e entraram:${FALTAM:- nenhuma}"
N=0; for f in $LISTAS $(sed -n 's#^\[project\]/dist/server/\([A-Za-z]*\.txt\)$#\1#p' "$T/arquivos.txt"); do [ -n "$(find . -maxdepth 1 -iname "$f" -size +0 -print -quit)" ] || { echo "  FALTA $f"; N=1; }; done
[ $N = 0 ] && echo "Sistemas: todos com o seu arquivo"
echo "Conta de GM: $(tem GM_ACCOUNT definida 'SEM a linha *GM_ACCOUNT')   Arena do Torneio: $ARENA   Cla: $(tem CLAN_INGAME ligado DESLIGADO)   Bellatra: $(tem EVENT_HARDCORE ligada DESLIGADA)"
echo "PRONTO! Mande o print desta tela na conversa."
