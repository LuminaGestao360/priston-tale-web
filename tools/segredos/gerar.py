#!/usr/bin/env python3
"""Writes the files of the rare creatures and of the hidden merchants (segredos.md). Run at the root of the repository:
    python3 tools/segredos/gerar.py [<site repository>]
With the site's folder it also writes src/lib/segredos-manifest.ts there (the files of the golden Hopy, for the game's file list).
"""
import colorsys, hashlib, os, re, shutil, sys
sys.path.insert(0, 'tools/conjuntos')
import chave_inx

SRV = '[project]/dist/server/'
MON, NPC = SRV + 'GameServer/Monster/', SRV + 'GameServer/NPC/'
OLD, NEW = 'char/monster/hopy/', 'char/monster/hopz/'		# "hopz": the folder's name is inside the model, with this length

# ---- the golden Hopy: the same model with another picture ----
def golden():
    os.makedirs('data/' + NEW, exist_ok=True)
    os.makedirs(SRV + NEW, exist_ok=True)
    for f in ('hopy.inx', 'hopy.smb', 'hopy.smd'):
        b = re.sub(rb'(?i)(monster\\)hopy\\', rb'\1Hopz\\', open('data/' + OLD + f, 'rb').read())
        for d in ('data/', SRV):
            open(d + NEW + f, 'wb').write(b)
    chave_inx.corrigir('data/' + NEW + 'hopy.inx', r'char\monster\hopy\hopy.inx')		# the key inside it comes from the path: with the old one the game refuses the model
    shutil.copyfile('data/' + NEW + 'hopy.inx', SRV + NEW + 'hopy.inx')
    b = bytearray(open('data/' + OLD + 'Monhobi.bmp', 'rb').read())		# 128 x 256, 24 bits, only the header is scrambled
    for i in range(54, 54 + 128 * 256 * 3, 3):
        h, s, v = colorsys.rgb_to_hsv(b[i + 2] / 255, b[i + 1] / 255, b[i] / 255)
        if 0.10 < h < 0.45:		# the green fur turns into gold, little by little towards the pale face, which only gets warmer
            w = max(0, min(1, (h - 0.17) / 0.05)) * max(0, min(1, (s - 0.25) / 0.2))
            r, g, bl = colorsys.hsv_to_rgb(0.118 + (h - 0.25) * 0.06, min(1, s * 0.92), min(1, v * (1 + 0.55 * w) + 0.10 * w))
            b[i], b[i + 1], b[i + 2] = round(bl * 255), round(g * 255), round(r * 255)
    open('data/' + NEW + 'Monhobi.bmp', 'wb').write(b)

# ---- creatures: a short life that Segredos.cpp takes 2 to 5 percent at a time, weak hits, no drops, almost no EXP ----
INF = '''*속성			적
*모델크기		{size}
*모양파일		"{model}"
{more}
*이름			"{name}"
*Name			"{name}"

*레벨			{level}
*활동시간		제한없음
*조직			1
*지능			{iq}
*품성			Neutral
*시야			300
*생명력			1000
*공격력			{hit}
*흡수율			0
*블럭율			0
*방어력			10
*공격속도		{speed}
*명중력			200
*특수공격률		0
*크기			소형
*공격범위		{reach}
*생체			0
*번개			0
*얼음			0
*불			0
*독			0
*매직			0
*몬스터종족		노멀
*이동속도		{walk}
*이동타입		0
*효과음			{sound}
*경험치			10
*아이템카운터		0
'''
CREATURES = {
    # level 60 is what makes the program grow him as he loses life (character.cpp, snCHAR_SOUND_NPC_MORIF)
    'RARO_Morif.inf': dict(size='1.2', model=r'char\npc\evenmorif\evenmorif.ini', more='*계급			200', name='Velho Morif', level=60, iq=10,
                           hit='4 8', speed=8, reach=150, walk=2, sound='MORIF'),
    'RARO_HopyDourado.inf': dict(size='1.4', model=r'char\monster\Hopz\hopy.INI', more='*화면보정		8	25', name='Hopy Dourado', level=20, iq=5,
                                 hit='2 4', speed=8, reach=40, walk=4, sound='HOPT'),
}

# ---- merchants: file, model, name, what they sell, what they say (one of the lines at each click). ASCII: the game's chat ----
MERCHANTS = {
    'segredo-minerio.npc': (r'char\npc\TN-011\TN-011.ini', 'Baruk, o Minerador', '방어구판매', 'PR101 PR102 PR103 PR104 PR105 PR106 PR107 PR108', [
        'Shhh! Se a guarda souber que tem veio aqui embaixo, acabou meu negocio.',
        'Minerio bom nao se compra na cidade. Se compra de quem tem a mao suja.',
        'Na Prisao Antiga 3 tem coisa escrita na parede. Eu li. Nao gostei.',
        'Amanha ja estou em outro lugar. Pedra parada cria musgo.']),
    'segredo-cristal.npc': (r'char\npc\TN-016\TN-016.ini', 'Mirela dos Cristais', '방어구판매', 'PR201 PR202 PR203 PR204 PR205 PR206 PR207 PR208', [
        'Cada cristal guarda uma cor que a nevoa tentou levar.',
        'Voce tambem ouve? A terra canta quando a gente para de correr.',
        'As abelhas sabem uma palavra que os homens esqueceram.',
        'Volte amanha. Se me achar, claro.']),
    'segredo-receita.npc': (r'char\npc\TN-009\TN-009.ini', 'Mestre Tome, o Sumido', '방어구판매', 'DR101 DR102 DR103 DR104 DR105 DR106 DR107', [
        'Dizem na cidade que eu morri. Deixe que digam: ninguem cobra imposto de morto.',
        'Receita de armadura boa nao fica em vitrine.',
        'Gorden so queria ouvir uma palavra. Ninguem teve coragem de dizer.',
        'Leve a receita ao mestre da mistura. E nao diga quem vendeu.']),
    'segredo-sheltom.npc': (r'char\npc\MN-011\MN-011.ini', 'Zaira, a Contrabandista', '방어구판매', 'OS121 OS122 OS123 OS124 OS125', [
        'Sheltom magico, sem pergunta e sem recibo.',
        'O velho do saco ja levou metade do meu estoque. Se o vir, bata por mim.',
        'O Lago da Ganancia devolve o que se pede com jeito. Dinheiro ele ja tem.',
        'Nunca durmo duas noites no mesmo mapa.']),
    'segredo-viagem.npc': (r'char\npc\Hermit\Hermit.ini', 'Eremita da Ultima Lamparina', '방어구판매', 'EC102 EC103 SE102 SE103 SE104', [
        'Chegou ate aqui? Entao voce precisa mesmo do que eu vendo: o caminho de volta.',
        'A luz acaba, a corda acaba. A teimosia nao.',
        'De noite certas palavras pesam mais. Experimente nas ruinas.',
        'Ela ainda espera, no fim da praia. So quer saber que nao foi esquecida.']),
}

def write(path, text):
    open(path, 'wb').write(text.replace('\n', '\r\n').encode('cp949'))

def main():
    golden()
    for f, c in CREATURES.items():
        write(MON + f, INF.format(**c))
    for f, (model, name, tab, items, says) in MERCHANTS.items():
        assert len(name) < 32 and all(len(s) < 120 and s.isascii() for s in says), f
        write(NPC + f, f'*속성		NPC\n*모양파일	"{model}"\n*계급		100\n\n*이름		"{name}"\n*Name		"{name}"\n\n*{tab}	{items}\n\n'
              + ''.join(f'*대화		"{s}"\n' for s in says))
    p = SRV + 'MonsterLoad.txt'
    t = open(p, 'rb').read()
    for f in CREATURES:
        if f.encode() not in t:
            t += (b'' if t.endswith(b'\n') else b'\n') + f.encode() + b'\n'
    open(p, 'wb').write(t)
    if len(sys.argv) > 1:
        lines = []
        for f in sorted(os.listdir('data/' + NEW), key=str.lower):
            b = open('data/' + NEW + f, 'rb').read()
            lines.append(f'  "{NEW}{f}\\t{len(b)}\\t{hashlib.blake2b(b, digest_size=8).hexdigest()}",\n')
        open(sys.argv[1] + '/src/lib/segredos-manifest.ts', 'w').write(
            '// Files of the golden Hopy (a rare creature, Segredos.cpp in the game repository), for the file list the site\n'
            '// serves (same reason as mount-manifest.ts). Written by tools/segredos/gerar.py in the game repository.\n'
            'export const SEGREDOS_MANIFEST_LINES = [\n' + ''.join(lines) + '];\n')

main()
