#!/bin/bash
# Troca so o ritmo de EXP (Aventura.txt, ver aventura.md). Nao reinicia nada: o servidor le o arquivo de novo em ate 5 minutos.
# No fim mostra onde os jogadores estao, com o tempo de cada um (so le).
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/curva/ritmo.sh -o /root/ritmo.sh && bash /root/ritmo.sh
#
# Para voltar ao ritmo de antes desta troca:  bash /root/ritmo.sh voltar

DIR=${DIR:-/opt/priston}
M=${M:-https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main}
cd "$DIR" || { echo "ERRO: nao achei $DIR, nada mudou"; exit 1; }
T=$(mktemp -d /tmp/ritmo.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
por() { cp "$1" Aventura.novo && chmod 644 Aventura.novo && mv -f Aventura.novo Aventura.txt; }		# mv: o servidor nunca le pela metade

if [ "$1" = voltar ]; then
  [ -s Aventura-antes.txt ] && por Aventura-antes.txt || { echo "Nao ha ritmo antigo guardado, nada mudou"; exit 1; }
  echo "PRONTO! Ritmo antigo de volta em ate 5 minutos."; exit 0
fi

grep -aqF EXP-NORMAL-1 server.exe || { echo "O server.exe desta VPS e antigo e nao conhece este ritmo. Nada mudou. Mande o print na conversa."; exit 1; }
curl -fsSL --retry 3 -o "$T/a" "$M/%5Bproject%5D/dist/server/Aventura.txt" || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
grep -q '^normal 300' "$T/a" && grep -q '^comeco 10 200\b' "$T/a" || { echo "O arquivo veio estranho, nada mudou. Rode de novo em 5 minutos."; exit 1; }

if cmp -s "$T/a" Aventura.txt; then echo "Ja estava com o ritmo novo."
else
  if [ -f Aventura.txt ]; then cp -f Aventura.txt Aventura-antes.txt || { echo "NAO CONSEGUI FAZER A COPIA, nada mudou"; exit 1; }; fi
  por "$T/a" || { echo "NAO CONSEGUI TROCAR, nada mudou"; exit 1; }
  echo "PRONTO! O ritmo novo de EXP vale em ate 5 minutos. Ninguem caiu e ninguem perde nivel."
fi
echo "Beta: $(grep -a '^exp ' Beta.txt 2>/dev/null || echo 'sem Beta.txt')"
DS=$(ls -d [Dd]ata[Ss]erver 2>/dev/null | head -1)
if [ -n "$DS" ] && curl -fsSL --retry 3 -o "$T/relatorio.py" "$M/tools/novidades/relatorio.py"; then python3 -I "$T/relatorio.py" "$DIR/$DS" 0; fi
echo "Mande o print desta tela na conversa."
