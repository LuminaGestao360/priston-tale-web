#!/bin/bash
# Baixa na pasta de dados do jogo (/opt/priston/data) os adornos de Ricarten, Pillai e Navisko (multiverso.md): Field/Ricarten/mv_*, os dois mapas com as copas coloridas (folhagem.py) e as pinturas
# renovadas das duas cidades (pinturas.txt, ao lado deste). So mexe em arquivos desses nomes e guarda os arquivos de antes em /root/pinturas-antes. Nao reinicia nada e pode rodar de novo quando quiser. Rode antes de publicar o site.
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/multiverso/dados.sh -o /root/multiverso.sh && bash /root/multiverso.sh
D=/opt/priston/data
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main
[ -d "$D/Field/Ricarten" ] || { echo "ERRO: nao achei $D/Field/Ricarten, nada mudou"; exit 1; }
T=$(mktemp -d /tmp/multiverso.XXXXXX) || exit 1; trap 'rm -rf "$T"' EXIT
curl -fsSL --retry 3 -o "$T/lista" "$R/data_manifest.txt" || { echo "FALHOU o download da lista, nada mudou"; exit 1; }
grep -E '^Field/(Ricarten/mv_|(Ricarten/village-2|forever-fall/pilai)\.smd	)' "$T/lista" > "$T/mv"
curl -fsSL --retry 3 -o "$T/pinturas" "$R/tools/multiverso/pinturas.txt" || { echo "FALHOU o download da lista de pinturas, nada mudou"; exit 1; }
awk -F'\t' 'NR==FNR{q[$0]=1;next} $1 in q' "$T/pinturas" "$T/lista" > "$T/pi"
[ "$(wc -l < "$T/pi")" = "$(wc -l < "$T/pinturas")" ] || { echo "ERRO: faltam pinturas na lista do jogo, nada mudou"; exit 1; }
cat "$T/pi" >> "$T/mv"
[ -s "$T/mv" ] || { echo "ERRO: a lista veio sem os adornos, nada mudou"; exit 1; }
total=0; novos=0; falhas=0
while IFS=$'\t' read -r nome tam _; do
  total=$((total+1)); f="$D/$nome"
  # sempre baixa e compara: um adorno refeito pode ter o mesmo tamanho
  if curl -fsSL --retry 3 -o "$T/a" "$R/data/$nome" </dev/null && [ "$(stat -c %s "$T/a")" = "$tam" ]; then
    cmp -s "$T/a" "$f" || { case "$nome" in */mv_*) ;; *) b=/root/pinturas-antes/$nome; [ -f "$f" ] && [ ! -e "$b" ] && mkdir -p "${b%/*}" && cp -p "$f" "$b" ;; esac; install -m 644 "$T/a" "$f.novo" && mv -f "$f.novo" "$f" && novos=$((novos+1)); }
  else
    falhas=$((falhas+1)); echo "  FALHOU: $nome"
  fi
done < "$T/mv"
[ "$falhas" = 0 ] || { echo "Faltaram $falhas de $total arquivos. Rode de novo antes de publicar o site."; exit 1; }
echo "PRONTO! $total arquivos conferidos, $novos novos. Ja pode publicar o site."
