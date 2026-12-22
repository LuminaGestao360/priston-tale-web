#!/bin/bash
# /usr/local/bin/curl (tools/espelho): so os enderecos do repositorio do jogo passam pelo espelho; o resto vai
# direto para o curl do sistema, sem mudar nada. Para desfazer: rm /usr/local/bin/curl
shopt -s nocasematch
for a in "$@"; do
  case "$a" in
    https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/*|https://github.com/LuminaGestao360/priston-tale-web/releases/download/*)
      exec python3 /opt/priston/espelho/espelho.py curl "$@";;
  esac
done
exec /usr/bin/curl "$@"
