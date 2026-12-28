#!/bin/bash
# Pacotes compactados dos mapas, monstros e NPCs na VPS (pacotes.md). Nao reinicia o jogo, nao mexe em contas nem no
# Caddy: so cria a pasta data/pacotes, que o navegador passa a usar sozinho.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/pacotes/instalar.sh -o /root/pacotes.sh && bash /root/pacotes.sh
#   bash /root/pacotes.sh desfazer      (o jogo volta a baixar arquivo por arquivo)
#
# Pode rodar de novo quando quiser.

DIR=/opt/priston
P=$DIR/pacotes
SAIDA=$DIR/data/pacotes
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/pacotes
[ -d "$DIR/data/char" ] || [ -d "$DIR/data/Char" ] || { echo "ERRO: nao achei os arquivos do jogo em $DIR/data, nada mudou"; exit 1; }

if [ "$1" = desfazer ]; then
  systemctl disable --now priston-pacotes.timer 2>/dev/null
  systemctl stop priston-pacotes.service 2>/dev/null
  rm -f "$SAIDA"/indice.gz "$SAIDA"/.feitos.json "$SAIDA"/*.bin
  echo "PRONTO! O jogo voltou a baixar arquivo por arquivo."
  exit 0
fi

echo "1/3 Conferindo o que precisa..."
LIVRE=$(df -Pm "$DIR" | awk 'NR==2{print $4}')
[ "$LIVRE" -ge 4500 ] || [ -s "$SAIDA/indice.gz" ] || { echo "ERRO: so ha $LIVRE MB livres no disco e os pacotes pedem 4500. Nada mudou. Mande um print para o Claude."; exit 1; }
python3 -c 'import numpy' 2>/dev/null || { apt-get update -qq; apt-get install -y -qq python3-numpy; } >/dev/null 2>&1
python3 -c 'import numpy' 2>/dev/null || echo "Aviso: sem o numpy os pacotes ficam uns 30% maiores. O resto continua."

echo "2/3 Baixando o programa..."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
curl -fsSL --retry 3 -o "$T/pacotes.py" "$RAW/pacotes.py" && python3 -m py_compile "$T/pacotes.py" || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
mkdir -p "$P" "$SAIDA" && chmod 755 "$SAIDA" && install -m 755 "$T/pacotes.py" "$P/pacotes.py" || { echo "ERRO ao preparar a pasta, nada mudou"; exit 1; }

echo "3/3 Ligando..."
cat > /etc/systemd/system/priston-pacotes.service <<'FIM'
[Unit]
Description=Pacotes compactados dos arquivos do jogo
[Service]
Type=oneshot
Nice=19
IOSchedulingClass=idle
CPUWeight=10
ExecStart=/usr/bin/python3 -u /opt/priston/pacotes/pacotes.py mapas /opt/priston/data /opt/priston/data/pacotes --livre-gb 2
FIM
cat > /etc/systemd/system/priston-pacotes.timer <<'FIM'
[Unit]
Description=Refaz os pacotes do que mudou nos arquivos do jogo
[Timer]
OnBootSec=5min
OnUnitInactiveSec=10min
[Install]
WantedBy=timers.target
FIM
systemctl daemon-reload && systemctl enable --now priston-pacotes.timer >/dev/null 2>&1 && systemctl start --no-block priston-pacotes.service \
  || { echo "ERRO ao ligar. O jogo continua como antes. Mande um print para o Claude."; exit 1; }
for _ in $(seq 1 90); do [ -s "$SAIDA/indice.gz" ] && break; systemctl is-failed -q priston-pacotes.service && break; sleep 2; done
if [ -s "$SAIDA/indice.gz" ]; then
  echo "PRONTO! Os primeiros pacotes ja estao no ar. Os outros sao feitos sozinhos, sem parar o jogo (de 10 minutos a uma hora)."
  echo "Pode fechar esta janela."
else
  journalctl -u priston-pacotes -n 15 --no-pager
  echo "NAO DEU CERTO, mas o jogo continua como antes. Mande um print para o Claude."
fi
