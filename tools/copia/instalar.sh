#!/bin/bash
# Liga a copia diaria das contas para o Google Drive (copia.md). Nao reinicia o jogo e nao muda nenhuma conta.
#
# Na VPS, como root, depois de publicar o drive.gs no Google:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/copia/instalar.sh -o /root/copia.sh && bash /root/copia.sh
#   bash /root/copia.sh desligar
#
# Pode rodar de novo quando quiser: guarda o endereco e a chave.

DIR=/opt/priston
C=$DIR/copia
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/copia
if [ "$1" = desligar ]; then
  systemctl disable --now priston-copia.timer; echo "PRONTO! A copia diaria foi desligada. O que ja esta no Drive continua la."; exit 0
fi
ls -d "$DIR"/[Dd]ata[Ss]erver >/dev/null 2>&1 || { echo "ERRO: nao achei as contas em $DIR, nada mudou"; exit 1; }

echo "1/3 Baixando o programa..."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
curl -fsSL --retry 3 -o "$T/copia.py" "$RAW/copia.py" && python3 -m py_compile "$T/copia.py" || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
mkdir -p "$C" && chmod 700 "$C" && install -m 700 "$T/copia.py" "$C/copia.py" || { echo "ERRO ao gravar em $C"; exit 1; }

if [ ! -s "$C/endereco" ]; then
  echo
  echo "Cole aqui o endereco que o Google mostrou (App da Web, termina em /exec) e aperte Enter:"
  read -r URL </dev/tty
  URL=$(echo "$URL" | tr -d '[:space:]')
  [[ $URL =~ ^https://script\.google\.com/macros/s/[A-Za-z0-9_-]+/exec$ ]] || { echo "Esse nao e o endereco certo: comeca com https://script.google.com/macros/s/ e termina em /exec. Rode de novo."; exit 1; }
  echo "$URL" > "$C/endereco"; NOVO=1
fi

echo "2/3 Mandando a primeira copia e baixando de volta para conferir (alguns minutos)..."
if ! python3 "$C/copia.py" enviar; then
  [ -z "$NOVO" ] || rm -f "$C/endereco"
  echo "NAO DEU CERTO. O jogo continua normal. Mande um print para o Claude."; exit 1
fi

echo "3/3 Ligando a copia de todo dia..."
cat > /etc/systemd/system/priston-copia.service <<'FIM'
[Unit]
Description=Copia das contas para o Google Drive
Wants=network-online.target
After=network-online.target
[Service]
Type=oneshot
Nice=15
IOSchedulingClass=idle
ExecStart=/usr/bin/python3 /opt/priston/copia/copia.py enviar
FIM
cat > /etc/systemd/system/priston-copia.timer <<'FIM'
[Unit]
Description=Copia das contas para o Google Drive, todo dia
[Timer]
OnCalendar=*-*-* 05:00:00
RandomizedDelaySec=15min
Persistent=true
[Install]
WantedBy=timers.target
FIM
systemctl daemon-reload && systemctl enable --now priston-copia.timer || { echo "ERRO ao ligar a copia de todo dia. Mande um print para o Claude."; exit 1; }
echo "PRONTO! A copia das contas vai para o seu Google Drive todo dia, as 5h. O jogo nao reiniciou."
