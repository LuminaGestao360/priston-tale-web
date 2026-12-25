#!/bin/bash
# Conta nova so pelo site (contas.md). Nao reinicia o jogo e nao muda nenhuma conta.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/contas/instalar.sh -o /root/contas.sh && bash /root/contas.sh
#   bash /root/contas.sh desligar

DIR=/opt/priston
RAW=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/contas
if [ "$1" = desligar ]; then
  systemctl disable --now priston-contas.service; rm -f "${DIR:?}"/[Dd]ata[Ss]erver/contas/vivo
  echo "PRONTO! Desligado: o jogo volta a aceitar qualquer ID novo, como antes."; exit 0
fi
[ -s "$DIR/painel/chave" ] || { echo "ERRO: falta o painel do site nesta VPS (painel/chave). Nada mudou."; exit 1; }
grep -aqF CONTAS-1 "$DIR/server.exe" || { echo "O programa do jogo nesta VPS ainda e o antigo. Atualize o jogo primeiro. Nada mudou."; exit 1; }
T=$(mktemp -d) || exit 1; trap 'rm -rf "${T:?}"' EXIT
curl -fsSL --retry 3 -o "$T/contas.py" "$RAW/contas.py" && python3 -m py_compile "$T/contas.py" || { echo "FALHOU O DOWNLOAD, nada mudou. Rode de novo."; exit 1; }
mkdir -p "$DIR/contas" && install -m 700 "$T/contas.py" "$DIR/contas/contas.py" || { echo "ERRO ao gravar em $DIR/contas"; exit 1; }
cat > /etc/systemd/system/priston-contas.service <<'FIM'
[Unit]
Description=Priston - conta nova so pelo site
Wants=network-online.target
After=network-online.target
[Service]
ExecStart=/usr/bin/python3 /opt/priston/contas/contas.py /opt/priston
Restart=always
RestartSec=10
Nice=5
[Install]
WantedBy=multi-user.target
FIM
rm -f "${DIR:?}"/[Dd]ata[Ss]erver/contas/vivo
systemctl daemon-reload && systemctl enable priston-contas.service && systemctl restart priston-contas.service || { echo "ERRO ao ligar. O jogo continua como antes. Mande um print para o Claude."; exit 1; }
for _ in $(seq 1 15); do
  sleep 1
  ls "$DIR"/[Dd]ata[Ss]erver/contas/vivo >/dev/null 2>&1 && { echo "PRONTO! Conta nova agora so nasce pelo site. Quem ja joga entra igual. O jogo nao reiniciou."; exit 0; }
done
echo "Instalado, mas o site ainda nao responde: falta clicar em Publicar no Lovable. Ate la o jogo aceita como antes, e depois liga sozinho."
