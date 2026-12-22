#!/bin/bash
# Instala o espelho do repositorio do jogo na VPS (espelho.md). Nao reinicia o jogo e nao mexe em contas.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/espelho/instalar.sh -o /root/espelho.sh && bash /root/espelho.sh
#   bash /root/espelho.sh desfazer      (volta a baixar direto do GitHub)
#
# Pode rodar de novo quando quiser: atualiza o programa do espelho e continua de onde parou.

DIR=/opt/priston
E=$DIR/espelho
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/espelho
[ -d "$DIR/data" ] || { echo "ERRO: nao achei $DIR/data, nada mudou"; exit 1; }

if [ "$1" = desfazer ]; then
  systemctl disable --now priston-espelho.timer 2>/dev/null
  rm -f /usr/local/bin/curl
  echo "PRONTO! Os comandos voltaram a baixar direto do GitHub. O programa ja publicado ficou no lugar."
  exit 0
fi

echo "1/4 Conferindo o que precisa..."
[ -x /usr/bin/curl ] || { echo "ERRO: nao achei /usr/bin/curl, nada mudou"; exit 1; }
if [ -e /usr/local/bin/curl ] && ! grep -q 'tools/espelho' /usr/local/bin/curl; then
  echo "ERRO: ja existe outro /usr/local/bin/curl, nada mudou. Mande um print para o Claude."; exit 1
fi
command -v git >/dev/null && command -v ssh-keygen >/dev/null || { apt-get update -qq; apt-get install -y -qq git openssh-client; }
command -v git >/dev/null && command -v ssh-keygen >/dev/null || { echo "ERRO: nao consegui instalar o git, nada mudou"; exit 1; }
LIVRE=$(df -Pm "$DIR" | awk 'NR==2{print $4}')
[ "$LIVRE" -ge 3000 ] || { echo "ERRO: so ha $LIVRE MB livres no disco e o espelho pede 3000. Nada mudou."; exit 1; }

echo "2/4 Baixando o programa do espelho..."
T=$(mktemp -d)
for f in espelho.py curl.sh; do curl -fsSL --retry 3 -o "$T/$f" "$RAW/$f" || { echo "FALHOU O DOWNLOAD, nada mudou"; rm -rf "$T"; exit 1; }; done
python3 -m py_compile "$T/espelho.py" && bash -n "$T/curl.sh" || { echo "O programa veio estranho, nada mudou"; rm -rf "$T"; exit 1; }
mkdir -p "$E" && install -m 755 "$T/espelho.py" "$E/espelho.py" && python3 "$E/espelho.py" preparar || { echo "ERRO ao preparar a pasta, nada mudou"; exit 1; }

echo "3/4 Copiando o repositorio (alguns minutos na primeira vez)..."
python3 "$E/espelho.py" atualizar || { echo "NAO CONSEGUI COPIAR. Os comandos continuam como antes. Mande um print para o Claude."; rm -rf "$T"; exit 1; }

echo "4/4 Ligando a atualizacao de minuto em minuto..."
cat > /etc/systemd/system/priston-espelho.service <<'FIM'
[Unit]
Description=Espelho do repositorio do jogo
After=network-online.target
[Service]
Type=oneshot
Nice=10
ExecStart=/usr/bin/python3 /opt/priston/espelho/espelho.py atualizar
FIM
cat > /etc/systemd/system/priston-espelho.timer <<'FIM'
[Unit]
Description=Espelho do repositorio do jogo, a cada minuto
[Timer]
OnBootSec=1min
OnUnitInactiveSec=1min
[Install]
WantedBy=timers.target
FIM
systemctl daemon-reload && systemctl enable --now priston-espelho.timer || { echo "ERRO ao ligar a atualizacao. Mande um print para o Claude."; exit 1; }
install -m 755 "$T/curl.sh" /usr/local/bin/curl
python3 "$E/espelho.py" estado
# o espelho avisa na saida de erros quando nao consegue e deixa o GitHub responder: aqui isso conta como falha
/usr/local/bin/curl -fsS -o "$T/prova.py" "$RAW/espelho.py" 2>"$T/avisos"
if [ -s "$T/prova.py" ] && [ ! -s "$T/avisos" ]; then
  rm -rf "$T"
  echo "PRONTO! Espelho no ar. O jogo nao reiniciou."
else
  cat "$T/avisos"; rm -rf "$T"; rm -f /usr/local/bin/curl
  echo "O espelho nao entregou os arquivos certos, entao deixei os comandos como antes. Mande um print para o Claude."; exit 1
fi
