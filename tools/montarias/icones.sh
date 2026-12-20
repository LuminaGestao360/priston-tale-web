#!/bin/bash
# Confere e baixa na pasta de dados do jogo (/opt/priston/data) os icones e modelos 3D dos itens das montarias
# (itSP180..itSP198) e as pastas char/mount. Nao reinicia nada.
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/montarias/icones.sh -o /root/icones.sh && bash /root/icones.sh
D=/opt/priston/data
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/data
[ -d "$D" ] || { echo "ERRO: nao achei $D"; exit 1; }
curl -fsSL -o /tmp/manifesto.txt https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/data_manifest.txt || { echo "FALHOU o download da lista"; exit 1; }
n=0; falta=0
while IFS=$'\t' read -r path size hash; do
  case "$path" in
    image/Sinimage/Items/Event/itSP18*|image/Sinimage/Items/Event/itSP19*|image/Sinimage/Items/DropItem/itSP18*|image/Sinimage/Items/DropItem/itSP19*|char/mount/*) ;;
    *) continue;;
  esac
  f="$D/$path"
  if [ -f "$f" ] && [ "$(stat -c %s "$f")" = "$size" ]; then continue; fi
  falta=$((falta+1))
  mkdir -p "$(dirname "$f")"
  if curl -fsSL -o "$f.tmp" "$R/$(echo "$path" | sed 's/ /%20/g')" && [ "$(stat -c %s "$f.tmp")" = "$size" ]; then
    mv -f "$f.tmp" "$f"; n=$((n+1))
  else
    rm -f "$f.tmp"; echo "  FALHOU: $path"
  fi
done < /tmp/manifesto.txt
chmod -R a+rX "$D/image/Sinimage/Items" "$D/char/mount" 2>/dev/null
echo "PRONTO! Faltavam $falta arquivos de montarias, baixei $n."
