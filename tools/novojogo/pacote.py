"""Escreve tools/novojogo/arquivos.txt: o que o atualizar.sh leva para a VPS (soma b2sum -l 64 e caminho no repositorio).
   python3 tools/novojogo/pacote.py      (rode por ultimo, depois de gerar mapas, monstros e drops)"""
import glob, hashlib, os, re
R = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..')); os.chdir(R)
S = '[project]/dist/server/'; e = lambda p: sorted(glob.glob(p.replace('[project]', '[[]project]')))
L = [f for f in e('data/Field/old/*/*.smd') + e(S + 'Field/old/*/*.smd') + e('data/Field/map/o_*.tga') + e(S + 'GameServer/Field/o_*.ase.sp[cmp]')
     if re.search(r'/o_(de|fore|ruin|forever-fall)-\d+(_hd)?\.', f, re.I)]
L += e('data/Field/old/novo/*.bmp') + e(S + 'GameServer/Monster/NJ_*.inf') + [S + n for n in ('MonsterLoad.txt', 'MonsterLimit.txt', 'StageSkip.txt', 'Nomes.txt', 'Contratos.txt')]
with open('tools/novojogo/arquivos.txt', 'w', encoding='utf-8', newline='\n') as o:
    for f in L: o.write(hashlib.blake2b(open(f, 'rb').read(), digest_size=8).hexdigest() + '  ' + f + '\n')
print(len(L), 'arquivos,', sum(os.path.getsize(f) for f in L) >> 20, 'MB')
