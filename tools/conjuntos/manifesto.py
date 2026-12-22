# Escreve as duas listas de arquivos dos conjuntos 150-200:
#   src/lib/gear-manifest.ts do site (o que o navegador pode pedir)
#   tools/conjuntos/arquivos.txt (o que o atualizar.sh baixa na VPS, formato do b2sum)
#   python3 tools/conjuntos/manifesto.py <commit base> <pasta do site>
import hashlib, os, re, subprocess, sys
R = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
base, site = sys.argv[1:3]
S = '[project]/dist/server/'
out = subprocess.run(['git', '-C', R, '-c', 'core.quotepath=off', 'diff', '--name-only', '--diff-filter=A', base, 'HEAD', '--', 'data', ':(literal)' + S + 'GameServer/OpenItem'],
                     capture_output=True, text=True, check=True).stdout.splitlines()
# os arquivos das masmorras tem lista propria
fora = {'data/' + l.strip() for l in open(os.path.join(R, 'tools/masmorras/arquivos-modelos.txt'))}
out = [f for f in out if f not in fora]
lines = []
for f in out:
    b = open(os.path.join(R, f), 'rb').read()
    name = 'server/' + f[len(S):] if f.startswith(S) else f[len('data/'):]
    lines.append('  "%s\\t%d\\t%s",' % (name, len(b), hashlib.blake2b(b, digest_size=8).hexdigest()))
quero = list(out)
quero += subprocess.run(['git', '-C', R, '-c', 'core.quotepath=off', 'grep', '-l', '-a', '-F', '-e', '//CONJUNTOS-150-200', '-e', '//TAXAS-DE-DROP', '--', ':(literal)' + S + 'GameServer/Monster'],
                        capture_output=True, text=True, check=True).stdout.splitlines()
# os 15 mapas dificeis do Novo Jogo+: onde nascem os monstros (servidor) e o mapa em si
quero += [f for f in subprocess.run(['git', '-C', R, '-c', 'core.quotepath=off', 'ls-files', '--', ':(literal)' + S + 'GameServer/Field', 'data/Field/old'],
                                    capture_output=True, text=True, check=True).stdout.splitlines()
          if re.search(r'/o_(de|fore|ruin|forever-fall|village(?=-1\.))-?\d+\.(ase\.sp[cmp]|smd)$', f, re.I) and f not in quero]
with open(os.path.join(R, 'tools/conjuntos/arquivos.txt'), 'w') as o:
    for f in quero:
        o.write(hashlib.blake2b(open(os.path.join(R, f), 'rb').read(), digest_size=8).hexdigest() + '  ' + f + '\n')
with open(os.path.join(site, 'src/lib/gear-manifest.ts'), 'w') as o:
    o.write('// Files of the level 150-200 gear sets, added to the file list the site serves (same reason as\n'
            '// mount-manifest.ts). Written by tools/conjuntos/manifesto.py in the game repository.\n'
            'export const GEAR_MANIFEST_LINES = [\n' + '\n'.join(lines) + '\n];\n')
print(len(lines))
