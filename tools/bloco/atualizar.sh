#!/bin/bash
# Bloco unico: asa que evolui (asas.md), pets que crescem (pets.md), Ordens de classe (ordem.md) e equilibrio das 11
# classes (classes.md), num reinicio so. Quem troca, copia, grava os personagens e volta sozinho e o
# tools/cidades/atualizar.sh; os arquivos e as marcas estao em tools/cidades/arquivos.txt.
# Este aqui so espera o programa novo ficar pronto e nao deixa reiniciar com gente jogando.
# Rodar ANTES do Publish no Lovable.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/bloco/atualizar.sh -o /root/bloco.sh && bash /root/bloco.sh
#
# Com alguem jogando ele para sem mudar nada; "bash /root/bloco.sh mesmo-assim" grava os personagens e troca.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
M=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/cidades
T=$(mktemp -d /tmp/bloco.XXXXXX); trap 'rm -rf "$T"' EXIT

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
  [ "$1" = mesmo-assim ] && return 0
  local n; n=$(jogando)
  [ "$n" = 0 ] && { echo "Ninguem jogando agora."; return 0; }
  if [ "$n" = "?" ] || [ -z "$n" ]; then echo "PAREI: nao consegui contar quantos estao jogando. Nada mudou. Mande o print desta tela na conversa."
  else echo "PAREI: $n jogando agora (o seu proprio jogo tambem conta). Nada mudou. Rode de novo quando todos sairem."; fi
  exit 1
}
ver_jogadores "$1"

echo "Conferindo se o programa novo esta pronto..."
baixar() { curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe; }
certo() { local t; [ -s "$T/server.exe" ] || return 1; while read -r t; do grep -aqF -- "$t" "$T/server.exe" || return 1; done < "$T/marcas.txt"; }
curl -fsSL --retry 3 -o "$T/arquivos.txt" $M/arquivos.txt && curl -fsSL --retry 3 -o "$T/cidades.sh" $M/atualizar.sh || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
sed -n 's/^marca //p' "$T/arquivos.txt" > "$T/marcas.txt"
grep -qF 'asa_esconder' "$T/marcas.txt" || { echo "A lista veio antiga, nada mudou. Rode de novo em 5 minutos."; exit 1; }
baixar 2>/dev/null
for i in $(seq 1 40); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixar 2>/dev/null
done
certo || { echo "O programa novo nao ficou pronto, nada mudou. Avise na conversa."; exit 1; }

ver_jogadores "$1"		# alguem pode ter entrado durante a espera
if [ "$1" = mesmo-assim ]; then COM_JOGADORES=1 bash "$T/cidades.sh"; else bash "$T/cidades.sh"; fi || { echo "O bloco NAO entrou. Mande o print desta tela na conversa."; exit 1; }
echo "Loja de Lembrancas: $(grep -c '^Lembrancas|' Loja.txt) itens."
echo "BLOCO UNICO NO AR: asa no nivel 40, noite neon de 6 minutos e torre Aeternum. Ja pode dar Publish. Mande o print desta tela na conversa."
