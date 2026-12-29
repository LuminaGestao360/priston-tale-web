#!/bin/bash
# Os 15 mapas novos do Novo Jogo+ (novojogo.md): mapas, texturas, mapas pequenos, NPCs, pontos de monstro, os 105 monstros
# novos com os drops, contratos, nomes e o server.exe que sabe onde ficam os portais. Tira os monstros NJ_ antigos.
# Nao toca em contas nem em personagens. Logo depois, aperte Publicar no Lovable: o jogo antigo nao conhece os mapas novos.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/novojogo/atualizar.sh -o /root/novojogo.sh && bash /root/novojogo.sh
#
# Com alguem jogando ele para sem mudar nada. Backup em /opt/priston/backup-novojogo-<data>. Se a porta 10017 nao abrir
# em 2 minutos, volta tudo sozinho. Pode rodar de novo sem problema.

DIR=${DIR:-/opt/priston}
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
M=${M:-https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main}
U=${U:-https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest}
BK=$DIR/backup-novojogo-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/novojogo.XXXXXX)
trap 'rm -rf "$T"' EXIT

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}
# dois pacotes ao mesmo tempo parariam o servidor um do outro no meio da troca
if pgrep -af '^bash /root/[a-z-]+\.sh' | grep -v '/root/novojogo\.sh' | grep -q .; then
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
ver_jogadores() {
  [ "$1" = mesmo-assim ] && return 0
  local n; n=$(jogando)
  [ "$n" = 0 ] && { echo "Ninguem jogando agora."; return 0; }
  if [ "$n" = "?" ] || [ -z "$n" ]; then echo "PAREI: nao consegui contar quantos estao jogando. Nada mudou. Mande o print desta tela na conversa."
  else echo "PAREI: $n jogando agora (o seu proprio jogo tambem conta). Nada mudou. Rode de novo quando todos sairem."; fi
  exit 1
}
ver_jogadores "$1"

echo "1/4 Baixando os mapas, os monstros e o programa (uns 220 MB, 1 a 4 minutos)..."
curl -fsSL --retry 3 -o "$T/arquivos.txt" "$M/tools/novojogo/arquivos.txt" && [ "$(wc -l < "$T/arquivos.txt")" -gt 250 ] || { echo "FALHOU O DOWNLOAD da lista, nada mudou. Rode de novo."; exit 1; }
baixarprog() { curl -fsSL --retry 3 -o "$T/server.exe" "$U/server.exe" && curl -fsSL --retry 3 -o "$T/SDL2.dll" "$U/SDL2.dll"; }
progcerto() { grep -aqF 'NOVOJOGO-15-MAPAS' "$T/server.exe" 2>/dev/null && [ -s "$T/SDL2.dll" ]; }
baixarprog
for i in $(seq 1 30); do
  progcerto && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (ate 15 minutos, o jogo segue no ar)."
  echo "  esperando... $(date +%H:%M)"; sleep 30; baixarprog
done
progcerto || { echo "O programa novo nao ficou pronto em 15 minutos. Nada mudou. Mande o print desta tela na conversa."; exit 1; }
# cada arquivo fica com o nome que ja tem na VPS (maiusculas mudam de um lugar para o outro); so baixa o que mudou
python3 -I - "$T" "$DIR" "$M" <<'PY' || { echo "ERRO ao montar a lista, nada mudou. Mande o print desta tela na conversa."; exit 1; }
import hashlib, os, sys, urllib.parse
t, raiz, m = sys.argv[1:]
S = "[project]/dist/server/"
def acha(rel):
    p = raiz
    for parte in rel.split("/"):
        nomes = os.listdir(p) if os.path.isdir(p) else []
        p = os.path.join(p, parte if parte in nomes else next((n for n in sorted(nomes) if n.lower() == parte.lower()), parte))
    return p
for d in ("GameServer/Monster", "GameServer/Field", "Field", "data/Field"):
    if not os.path.isdir(acha(d)): sys.exit("nao achei a pasta " + d)
soma = lambda p: hashlib.blake2b(open(p, "rb").read(), digest_size=8).hexdigest()
da_pagina, fica = set(), set()
with open(t + "/somas", "w") as s, open(t + "/baixar", "w") as b, open(t + "/trocas", "w") as o:
    for i, l in enumerate(open(t + "/arquivos.txt", encoding="utf-8")):        # data/ vem primeiro na lista
        h, f = l.rstrip("\n").split("  ", 1)
        dest = acha(f[len(S):] if f.startswith(S) else f)
        real = os.path.realpath(dest)
        if f.startswith(S) and real in da_pagina: continue      # a mesma pasta serve aos dois: vale o arquivo da pagina
        if not f.startswith(S): da_pagina.add(real)
        if "/Monster/NJ_" in f: fica.add(os.path.basename(dest).lower())
        if os.path.isfile(dest) and soma(dest) == h: continue
        s.write("%s  %s/f%d\n" % (h, t, i))
        b.write('url = "%s/%s"\noutput = "%s/f%d"\n' % (m, urllib.parse.quote(f), t, i))
        o.write("%s/f%d\t%s\n" % (t, i, os.path.relpath(dest, raiz)))
mon = acha("GameServer/Monster")
with open(t + "/sai", "w") as o:
    for n in os.listdir(mon):
        if n.lower().startswith("nj_") and n.lower().endswith(".inf") and n.lower() not in fica: o.write(os.path.relpath(os.path.join(mon, n), raiz) + "\n")
PY
printf '%s\t%s\n' "$T/server.exe" server.exe "$T/SDL2.dll" SDL2.dll >> "$T/trocas"
if [ -s "$T/baixar" ]; then
  split -l 80 "$T/baixar" "$T/parte."      # cada arquivo ocupa duas linhas
  for p in "$T"/parte.*; do curl -fsSL --retry 3 -K "$p" & done; wait
  b2sum -l 64 --quiet -c "$T/somas" >/dev/null 2>&1 || { echo "ALGUM ARQUIVO NAO VEIO INTEIRO, nada mudou. Espere 5 minutos e rode de novo."; exit 1; }
fi

ver_jogadores "$1"		# alguem pode ter entrado durante o download
echo "2/4 Parando o servidor (backup em $BK)..."
mkdir -p "$BK/arquivos"; : > "$BK/novos.txt"
copiar() {
  while IFS=$'\t' read -r _ f; do
    if [ -f "$f" ]; then cp -f --parents "$f" "$BK/arquivos"/ || return 1; else echo "$f" >> "$BK/novos.txt"; fi
  done < "$T/trocas"
  while read -r f; do cp -f --parents "$f" "$BK/arquivos"/ || return 1; done < "$T/sai"
}
copiar || { echo "NAO CONSEGUI FAZER A COPIA (disco cheio?), nada mudou"; rm -rf "$BK"; exit 1; }
parar

echo "3/4 Trocando os arquivos..."
trocar() {
  while IFS=$'\t' read -r n f; do mkdir -p "$(dirname "$f")" && cp -f "$n" "$f" || return 1; done < "$T/trocas"
  while read -r f; do rm -f "$f"; done < "$T/sai"
  chmod -R a+rX data/[Ff]ield
}
echo "4/4 Ligando o servidor (ate 2 minutos)..."
if trocar && religar; then
  echo "PRONTO! Servidor no ar com os 15 mapas novos do New Game Plus. Agora aperte Publicar no Lovable e mande o print desta tela na conversa."
  exit 0
fi
echo "NAO DEU CERTO, voltando o anterior..."
parar
while read -r f; do rm -f "$f"; done < "$BK/novos.txt"
cp -rf "$BK/arquivos/." "$DIR"/
religar && echo "ANTERIOR DE VOLTA, o jogo esta no ar como antes. Mande um print para o Claude." || echo "NAO VOLTOU. Mande um print para o Claude."
exit 1
