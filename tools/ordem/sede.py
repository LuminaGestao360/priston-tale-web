#!/usr/bin/env python3
r"""Escreve os NPCs das Ordens: os 11 Mestres (sede-*.npc), as 11 estatuas (salao-*.npc) e o mapa 47 so com armazem e loja.

  python3 tools/ordem/sede.py      escreve GameServer/NPC/{sede,salao}-*.npc e GameServer/Field/o_village-2.ase.spc

Rode aqui no repositorio e grave o resultado: os arquivos vao prontos para a VPS (tools/cidades/arquivos.txt).
Quem poe Mestre e estatua no mundo e o server.exe (OrdemCasas.cpp), nos lugares das linhas casa, estatua e morador do
Ordem.txt: nenhum .spc de cidade ou de mapa muda. O .spc tem 100 registros de 504 bytes (smTRNAS_PLAYERINFO).
O codigo do NPC (*telepor) e 150 + classe para o Mestre e 180 + classe para a estatua: Svr_Damge.cpp e Ordem.cpp.
"""
import math, os, struct

BASE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "[project]", "dist", "server", "GameServer")
REC, NREC = 504, 100
CX, CZ = -130080, -83550     # centro do jardim; as 11 estatuas ficam em roda dele (Casas_ConfigStart)

# classe, arquivo, nome, modelo, fala
MESTRES = [
    (1, "lutador", "Mestre Gorvath", r"char\monster\d_fi\dfi.ini", "Aperte a minha mao com forca. Quero saber quem chegou."),
    (2, "mecanico", "Mestre Halbrecht", r"char\monster\d_meca\dmeca.ini", "Escute. Ainda gira, la embaixo. Enquanto girar, ha conserto."),
    (3, "arqueira", "Mestra Elysande", r"char\monster\d_ar\dar.ini", "O vento me avisou de voce antes dos seus passos."),
    (4, "pikeman", "Mestre Dravenn", r"char\monster\d_pa\dpike.ini", "Fique onde a ponta da lanca alcanca. Dali para tras e casa."),
    (5, "atalanta", "Mestra Kyrenne", r"char\monster\d_atal\datal.ini", "Falta um nome na nossa pedra. Pode ser o seu."),
    (6, "cavaleiro", "Mestre Aldric", r"char\monster\d_kn\dkn.ini", "De pe, soldado. Aqui ninguem se ajoelha para a nevoa."),
    (7, "mago", "Mestre Orivald", r"char\monster\d_magi\dmagi.ini", "Diga o seu nome devagar. Nomes sao a magia mais antiga."),
    (8, "sacerdotisa", "Mestra Seraphine", r"char\monster\d_pr\dpr.ini", "Sente-se um pouco. Eu guardo o que voce nao consegue carregar."),
    (9, "assassina", "Mestra Nyssara", r"char\npc\Skadi\Skadi.ini", "Voce olhou para mim. A maioria so olha para a sombra."),
    (10, "xama", "Mestre Tukar", r"char\npc\Hermit\Hermit.ini", "Os antigos falaram de voce a noite toda. Nem me deixaram dormir."),
    (11, "artista-marcial", "Mestra Yulan", r"char\npc\Jin\Jin.ini", "Respire. O corpo lembra o que a cabeca perdeu."),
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


def npc(name, model, talk, code, nota):
    return f'''*속성\t\tNPC
*모양파일\t"{model}"
*레벨\t\t100

// 0 = fica parado no lugar, mesmo com um modelo que sabe andar (character.cpp)
*이동범위\t0

*이름\t\t"{name}"
*Name\t\t"{name}"

*대화\t\t"{talk}"

// {nota}
*텔레포트\t{code}
'''.replace("\n", "\r\n").encode("cp949")


def main():
    for cls, f, name, model, talk in MESTRES:
        with open(os.path.join(BASE, "NPC", "sede-" + f + ".npc"), "wb") as fo:
            fo.write(npc(name, model, talk, 150 + cls,
                         "Mestre da Ordem (Ordem.cpp, ordem.md): 150 + classe abre a janela da Ordem dele na pagina."))
        # a estatua mostra o Mestre ate a Ordem ter o primeiro Espelho do mes; dai em diante OrdemCasas.cpp troca corpo e nome
        with open(os.path.join(BASE, "NPC", "salao-" + f + ".npc"), "wb") as fo:
            fo.write(npc("Estatua de " + name.split()[1], model, "O Espelho do mes desta Ordem fica aqui.", 180 + cls,
                         "Estatua do Espelho do mes (OrdemCasas.cpp, ordem.md): 180 + classe abre o Espelho na pagina."))
    tpl = open(os.path.join(BASE, "Field", "village-2.ase.spc"), "rb").read(REC)
    recs = [record(tpl, name, model, f, x, z, h, (CX, CZ)) for f, name, model, x, z, h in OUTROS]
    with open(os.path.join(BASE, "Field", "o_village-2.ase.spc"), "wb") as fo:
        fo.write(b"".join(recs) + bytes(REC * (NREC - len(recs))))
    print(len(MESTRES), "Mestres,", len(MESTRES), "estatuas e", len(recs), "NPCs no Salao das Onze")


if __name__ == "__main__":
    main()
