#!/bin/bash
# Only installs the immutable, separately compiled release: online counter + every save written to disk.
set -Eeuo pipefail
DIR=${PRISTON_DIR:-/opt/priston}
COMMIT=f990b27e02bb7e78d2f3d599b71fe9a0a20231ca
REPO=LuminaGestao360/priston-tale-web
test "$(id -u)" = 0 || { echo 'Entre na VPS como root.'; exit 1; }
cd "$DIR"
test -f server.exe && test -f painel/exportar.py && test -d DataServer
test "$(systemctl show priston.service -p WorkingDirectory --value)" = "$DIR" || {
  echo 'O servico nao aponta para a pasta esperada. Nada foi alterado.'; exit 1;
}
systemctl is-active --quiet priston.service || { echo 'O servidor precisa estar funcionando antes da atualizacao.'; exit 1; }
for file in server.exe painel/exportar.py; do
  case "$(realpath "$file")" in "$DIR"/*) ;; *) echo 'Arquivo fora da pasta do jogo. Nada foi alterado.'; exit 1;; esac
done
STAGE=$(mktemp -d "$DIR/.online-XXXXXX")
BACKUP="$DIR/backup-online-$(date +%Y%m%d-%H%M%S)"
TOUCHED=0
SUCCESS=0
cleanup() {
  code=$?
  trap - EXIT
  if [ "$TOUCHED" = 1 ] && [ "$SUCCESS" != 1 ]; then
    echo 'A verificacao falhou. Restaurando o programa anterior...'
    systemctl stop priston.service || true
    cp -p "$BACKUP/server.exe" "$DIR/server.exe"
    cp -p "$BACKUP/exportar.py" "$DIR/painel/exportar.py"
    if [ -f "$BACKUP/SDL2.dll" ]; then cp -p "$BACKUP/SDL2.dll" "$DIR/SDL2.dll"; fi
    rm -f "$DIR/DataServer/players-online.json"
    systemctl restart priston.service || true
    systemctl start priston-painel.service || true
    echo "Copia de seguranca em $BACKUP. Personagens e senhas nao foram substituidos."
  fi
  rm -rf "$STAGE"
  exit "$code"
}
trap cleanup EXIT

BITS=$(python3 - <<'PY'
import struct
with open('server.exe', 'rb') as f:
    if f.read(2) != b'MZ': raise SystemExit('server.exe invalido')
    f.seek(0x3c); offset = struct.unpack('<I', f.read(4))[0]
    f.seek(offset)
    if f.read(4) != b'PE\0\0': raise SystemExit('server.exe invalido')
    machine = struct.unpack('<H', f.read(2))[0]
    if machine not in (0x14c, 0x8664): raise SystemExit('arquitetura desconhecida')
    print(64 if machine == 0x8664 else 32)
PY
)
TAG="players-online${BITS}-${COMMIT}"
echo "1/4 Conferindo versao isolada de $BITS bits..."
curl --retry 2 -fsSL "https://api.github.com/repos/$REPO/releases/tags/$TAG" -o "$STAGE/release.json"
python3 - "$STAGE" "$COMMIT" "$BITS" <<'PY'
import json, re, sys
from pathlib import Path
folder, commit, bits = sys.argv[1:]
r = json.loads(Path(folder, 'release.json').read_text())
if r.get('target_commitish') != commit: raise SystemExit('Release nao corresponde ao commit esperado')
for name in (['server.exe', 'SDL2.dll'] if bits == '64' else ['server.exe']):
    a = next((a for a in r.get('assets', []) if a.get('name') == name), None)
    digest = a.get('digest', '') if a else ''
    if not re.fullmatch('sha256:[a-f0-9]{64}', digest): raise SystemExit('Sem verificacao de integridade: ' + name)
    Path(folder, name + '.sha256').write_text(digest[7:] + '  ' + name + '\n')
PY
FILES=(server.exe)
if [ "$BITS" = 64 ]; then FILES+=(SDL2.dll); fi
for file in "${FILES[@]}"; do
  curl --retry 2 -fsSL "https://github.com/$REPO/releases/download/$TAG/$file" -o "$STAGE/$file"
  (cd "$STAGE" && sha256sum -c "$file.sha256")
done
# Requires publishing the updated site first. An old exporter is refused.
curl --retry 2 -fsSL https://eternalpriston.lovable.app/api/public/vps/exportar-painel.py -o "$STAGE/exportar.py"
grep -q 'def read_presence(now)' "$STAGE/exportar.py" || { echo 'Publique primeiro o site atualizado. Nada foi alterado.'; exit 1; }
python3 -m py_compile "$STAGE/exportar.py"
# The running program may still hold up to 30 minutes of play in memory only: never stop it
# over players unless the owner says so.
ONLINE=$(python3 - <<'PY'
import json,time
try:
    r=json.load(open('DataServer/players-online.json'))
    ok=type(r['online']) is int and type(r['at']) is int and 0<=time.time()-r['at']<=90
    print(r['online'] if ok else -1)
except Exception: print(-1)
PY
)
if [ "$ONLINE" -gt 0 ] && [ "${COM_JOGADORES:-0}" != 1 ]; then
  echo "Ha $ONLINE jogador(es) no jogo agora. Quem estiver jogando perde o que fez nos ultimos minutos."
  echo 'Peca para sairem pelo menu do jogo (ESC > Sair) e rode de novo. Nada foi alterado.'
  echo "Para atualizar mesmo assim: COM_JOGADORES=1 bash $DIR/painel/ligar-online.sh"
  exit 0
fi
echo '2/4 Copiando o programa anterior e preservando os dados...'
mkdir -m 700 "$BACKUP"
cp -p server.exe "$BACKUP/server.exe"
cp -p painel/exportar.py "$BACKUP/exportar.py"
if [ "$BITS" = 64 ]; then
  test -f SDL2.dll
  case "$(realpath SDL2.dll)" in "$DIR"/*) ;; *) exit 1;; esac
  cp -p SDL2.dll "$BACKUP/SDL2.dll"
fi
TOUCHED=1
systemctl stop priston.service
tar czf "$BACKUP/dados.tgz" DataServer
tar tzf "$BACKUP/dados.tgz" >/dev/null
echo '3/4 Instalando somente o programa e o exportador...'
cp "$STAGE/server.exe" server.exe
if [ "$BITS" = 64 ]; then cp "$STAGE/SDL2.dll" SDL2.dll; fi
cp "$STAGE/exportar.py" painel/exportar.online-novo
mv painel/exportar.online-novo painel/exportar.py
rm -f DataServer/players-online.json
systemctl restart priston.service
echo '4/4 Verificando o servidor e a medicao real (ate 2 minutos)...'
for i in $(seq 1 40); do
  if systemctl is-active --quiet priston.service && ss -ltn | grep -q ':10017' && python3 - <<'PY'
import json,time
try:
    r=json.load(open('DataServer/players-online.json'))
    assert type(r['online']) is int and r['online']>=0
    assert type(r['at']) is int and 0<=time.time()-r['at']<=90
except Exception: raise SystemExit(1)
PY
  then
    systemctl start priston-painel.service
    python3 - <<'PY'
import importlib.util, json, pathlib, time
s=importlib.util.spec_from_file_location('panel', 'painel/exportar.py')
m=importlib.util.module_from_spec(s); s.loader.exec_module(m)
m.BASE=str(pathlib.Path.cwd())
key=pathlib.Path('painel/chave').read_text().strip()
r=json.loads(pathlib.Path('data/painel', key, 'status.json').read_text())
presence=m.read_presence(int(time.time()))
assert presence is not None
assert type(r.get('online')) is int and time.time()-r['at']<=120
assert r['online']==presence['online']
print('PRONTO: %d jogadores online. Personagens e senhas preservados. O progresso agora e gravado a cada minuto.' % r['online'])
PY
    SUCCESS=1
    exit 0
  fi
  sleep 3
done
echo 'O servidor nao passou na verificacao.'
exit 1