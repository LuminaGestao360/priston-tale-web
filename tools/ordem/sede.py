#!/usr/bin/env python3
r"""Monta a Sede das Ordens (mapa 47, a antiga Ricarten): os 11 Mestres em roda no jardim, o armazem e a loja.

  python3 tools/ordem/sede.py      escreve GameServer/NPC/sede-*.npc e GameServer/Field/o_village-2.ase.spc em dist/server

Rode aqui no repositorio e grave o resultado: os arquivos vao prontos para a VPS (tools/cidades/arquivos.txt).
O .spc tem 100 registros de 504 bytes (smTRNAS_PLAYERINFO), como em tools/npc-teste/npc_teste.py; o de antes trazia
uma copia dos NPCs de Ricarten. O codigo do NPC (*telepor) e 150 + classe: veja Svr_Damge.cpp e Ordem.cpp.
"""
import math, os, struct

BASE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "[project]", "dist", "server", "GameServer")
REC, NREC = 504, 100
CX, CZ, RAIO = -130080, -83550, 600     # centro do jardim e raio da roda; o chao ali e plano

# classe, arquivo, nome, modelo, fala, altura do chao no lugar dele
MESTRES = [
    (1, "lutador", "Mestre Gorvath", r"char\monster\d_fi\dfi.ini", "Aperte a minha mao com forca. Quero saber quem chegou.", 202),
    (2, "mecanico", "Mestre Halbrecht", r"char\monster\d_meca\dmeca.ini", "Escute. Ainda gira, la embaixo. Enquanto girar, ha conserto.", 207),
    (3, "arqueira", "Mestra Elysande", r"char\monster\d_ar\dar.ini", "O vento me avisou de voce antes dos seus passos.", 202),
    (4, "pikeman", "Mestre Dravenn", r"char\monster\d_pa\dpike.ini", "Fique onde a ponta da lanca alcanca. Dali para tras e casa.", 204),
    (5, "atalanta", "Mestra Kyrenne", r"char\monster\d_atal\datal.ini", "Falta um nome na nossa pedra. Pode ser o seu.", 209),
    (6, "cavaleiro", "Mestre Aldric", r"char\monster\d_kn\dkn.ini", "De pe, soldado. Aqui ninguem se ajoelha para a nevoa.", 212),
    (7, "mago", "Mestre Orivald", r"char\monster\d_magi\dmagi.ini", "Diga o seu nome devagar. Nomes sao a magia mais antiga.", 212),
    (8, "sacerdotisa", "Mestra Seraphine", r"char\monster\d_pr\dpr.ini", "Sente-se um pouco. Eu guardo o que voce nao consegue carregar.", 206),
    (9, "assassina", "Mestra Nyssara", r"char\npc\Skadi\Skadi.ini", "Voce olhou para mim. A maioria so olha para a sombra.", 203),
    (10, "xama", "Mestre Tukar", r"char\npc\Hermit\Hermit.ini", "Os antigos falaram de voce a noite toda. Nem me deixaram dormir.", 203),
    (11, "artista-marcial", "Mestra Yulan", r"char\npc\Jin\Jin.ini", "Respire. O corpo lembra o que a cabeca perdeu.", 202),
]
# arquivo que ja existe, nome, modelo, x, z, altura
OUTROS = [
    ("ricarden-warehouse", "Warehouse", r"char\npc\TN-010\TN-010.ini", -130150, -84270, 212),
    ("ricarden-store", "Store", r"char\npc\TN-005\TN-005.ini", -129970, -84270, 212),
]


def field(text, n):
    b = text.encode("ascii")
    assert len(b) < n, text
    return b + b"\0" * (n - len(b))


def record(tpl, name, model, npc, x, z, h, look):
    """Um NPC em (x, z), virado para o ponto look."""
    r = bytearray(tpl)
    r[8:40], r[40:104], r[104:168] = field(name, 32), field(model, 64), field("GameServer\\npc\\" + npc + ".npc", 64)
    angle = int(math.atan2(look[0] - x, look[1] - z) * 4096 / (2 * math.pi)) % 4096
    struct.pack_into("<I6i", r, 472, 0, int(x * 256), int((h + 2) * 256), int(z * 256), 0, angle, 0)
    return bytes(r)


def main():
    for cls, f, name, model, talk, _ in MESTRES:
        text = f'''*속성\t\tNPC
*모양파일\t"{model}"
*레벨\t\t100

// 0 = fica parado no lugar, mesmo com um modelo que sabe andar (character.cpp)
*이동범위\t0

*이름\t\t"{name}"
*Name\t\t"{name}"

*대화\t\t"{talk}"

// Mestre da Ordem na Sede (Ordem.cpp, ordem.md): 150 + classe abre a janela da Ordem dele na pagina.
*텔레포트\t{150 + cls}
'''
        with open(os.path.join(BASE, "NPC", "sede-" + f + ".npc"), "wb") as fo:
            fo.write(text.replace("\n", "\r\n").encode("cp949"))
    path = os.path.join(BASE, "Field", "o_village-2.ase.spc")
    tpl = open(os.path.join(BASE, "Field", "village-2.ase.spc"), "rb").read(REC)
    recs = []
    for i, (_, f, name, model, _, h) in enumerate(MESTRES):
        a = math.pi / 2 - i * 2 * math.pi / len(MESTRES)     # o Lutador ao norte, os outros no sentido do relogio
        x, z = CX + RAIO * math.cos(a), CZ + RAIO * math.sin(a)
        recs.append(record(tpl, name, model, "sede-" + f, x, z, h, (CX, CZ)))
    for f, name, model, x, z, h in OUTROS:
        recs.append(record(tpl, name, model, f, x, z, h, (CX, CZ)))
    data = b"".join(recs) + bytes(REC * (NREC - len(recs)))
    with open(path, "wb") as fo:
        fo.write(data)
    print(len(recs), "NPCs na Sede")


if __name__ == "__main__":
    main()
