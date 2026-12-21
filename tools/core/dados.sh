#!/bin/bash
# Baixa na pasta de dados do jogo (/opt/priston/data) as listas de mapas do Teleport Core (paginas 4 e 5). Nao reinicia nada.
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/core/dados.sh -o /root/core.sh && bash /root/core.sh
D=/opt/priston/data
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/data/image/Sinimage/help
[ -d "$D/image/Sinimage/help" ] || { echo "ERRO: nao achei $D/image/Sinimage/help"; exit 1; }
for n in 4 5; do
  curl -fsSL -o "/tmp/core$n.sin" "$R/haTeleport_Field%5B$n%5D.sin" && grep -q "Page$n" "/tmp/core$n.sin" || { echo "FALHOU o download da pagina $n, nada mudou"; exit 1; }
done
for n in 4 5; do cp -f "/tmp/core$n.sin" "$D/image/Sinimage/help/haTeleport_Field[$n].sin"; done
chmod a+r "$D"/image/Sinimage/help/haTeleport_Field*.sin
echo "PRONTO! Paginas 4 e 5 do Teleport Core atualizadas."
