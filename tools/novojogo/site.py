"""Leva para o site (eternalpriston) o que mudou nos mapas do Novo Jogo+: chefes e horarios da Jornada, os modelos que cada
mapa baixa antes (preload.js) e as somas dos arquivos novos (a lista do site e um arquivo antigo).

  python3 tools/novojogo/site.py <pasta do eternalpriston>        depois de gerar.py e mapas/gerar.py; o Atlas: scripts/atlas/gerar.py
"""
import glob, json, os, re, sys

SITE = sys.argv[1]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRV, DATA = os.path.join(ROOT, '[project]', 'dist', 'server'), os.path.join(ROOT, 'data')
sys.path.insert(0, os.path.join(ROOT, '[project]', 'src', 'web'))
from make_manifest import file_hash     # noqa: E402

le = lambda p: open(p, encoding='utf-8', newline='').read()
nomes = dict(l.split('|')[1:3] for l in le(os.path.join(SRV, 'Nomes.txt')).splitlines() if l.startswith('monstro|'))
modelo = {}
for f in glob.glob(os.path.join(glob.escape(SRV), 'GameServer', 'Monster', 'NJ_*.inf')):
    t = open(f, 'rb').read().decode('cp949')
    modelo[re.search(r'\*이름\s+"([^"]*)"', t)[1]] = re.search(r'\*모양파일\s+"([^"]*)"', t)[1].replace('\\', '/').lower().rsplit('/', 1)[0]

jornada, preload = (os.path.join(SITE, 'src', 'game-page-site', f) for f in ('jornada-historia.js', 'preload.js'))
J, P = le(jornada), le(preload)
achou = re.search(r'var MAP_FOLDERS = (\{.*?\});', P); pastas = json.loads(achou[1])
for f in sorted(glob.glob(os.path.join(glob.escape(SRV), 'GameServer', 'Field', 'o_*.spm'))):
    t = open(f, 'rb').read().decode('cp949'); mapa = os.path.basename(f)[:-8].lower()
    gente = re.findall(r'(?m)^\*출연자[ \t]+"([^"]*)"', t); chefe = re.search(r'(?m)^\*출연자두목[ \t]+"([^"]*)"[ \t]+"[^"]*"[ \t]+\d+[ \t]+([\d ]+)', t)
    if not gente or gente[0] not in modelo: continue
    pastas[mapa] = sorted({modelo[n] for n in gente + ([chefe[1]] if chefe else [])}) + [p for p in pastas[mapa] if p.startswith('char/npc/')]
    if not chefe: continue
    horas = ', '.join(str(h) for h in sorted(map(int, chefe[2].split())))
    J, k = re.subn(r'("%s": \[\s*\d+,\s*\d+,\s*)\[\[.*?\]\]\]' % re.escape(mapa), lambda m: '%s[["%s", [%s]]]' % (m[1], nomes.get(chefe[1], chefe[1]), horas), J, flags=re.S)
    assert k == 1, mapa
open(jornada, 'w', encoding='utf-8', newline='').write(J)
open(preload, 'w', encoding='utf-8', newline='').write(P[:achou.start(1)] + json.dumps(pastas, separators=(',', ':')) + P[achou.end(1):])

arquivos = [f for f in glob.glob(DATA + '/Field/old/novo/*') + glob.glob(DATA + '/Field/map/o_*.tga') + glob.glob(DATA + '/Field/old/*/o_*.smd')
            if re.search(r'/novo/|/o_(fore-|forever-fall-|ruin-|de-)', f, re.I)]
L = ['  "%s\\t%d\\t%s",' % (os.path.relpath(f, DATA).replace(os.sep, '/'), os.path.getsize(f), file_hash(f)) for f in sorted(arquivos)]
open(os.path.join(SITE, 'src', 'lib', 'novojogo-manifest.ts'), 'w', encoding='utf-8').write(
    '// The Novo Jogo+ maps (game repository novojogo.md), for the file list the site serves (same reason as\n'
    '// mount-manifest.ts). Written by the game repository\'s tools/novojogo/site.py.\nexport const NOVOJOGO_MANIFEST_LINES = [\n' + '\n'.join(L) + '\n];\n')
print(len(L), 'arquivos')
