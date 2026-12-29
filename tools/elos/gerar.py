#!/usr/bin/env python3
"""Os 66 Elos (elos.md): os nomes e a forca de cada classe saem daqui para o servidor e para a pagina.

    python3 tools/elos/gerar.py <pasta do repositorio do site>

Escreve [project]/src/SrcServer/ElosTabela.h e a parte entre as marcas ELOS de src/game-page-site/elos.js.
O numero de um Elo e classe menor * 100 + classe maior (307 = Arqueira e Mago) e fica gravado nos livros: nao mude.
"""
import json, os, re, sys, unicodedata

# metade de cada classe: (o que faz, valor). A ordem e a das classes do jogo.
CLASSES = [
    ("Lutador", "dano", 3),
    ("Mecânico", "escudo", 4),
    ("Arqueira", "critico", 4),
    ("Pikeman", "barra", 6),
    ("Atalanta", "velocidade", 5),
    ("Cavaleiro", "guarda", 8),
    ("Mago", "dom", 5),
    ("Sacerdotisa", "cura", 5),
    ("Assassina", "olho", 8),
    ("Xamã", "mana", 6),
    ("Artista Marcial", "pausa", 25),
]
NOMES = {
    101: "Duelo de Irmãos", 102: "Martelo e Bigorna", 103: "Flecha na Brecha", 104: "Muralha Partida",
    105: "Carga da Aurora", 106: "Aço Jurado", 107: "Lâmina em Chamas", 108: "Fúria Abençoada",
    109: "Corte Duplo", 110: "Ira Ancestral", 111: "Punho e Machado",
    202: "Engrenagem Gêmea", 203: "Virote de Aço", 204: "Broca do Abismo", 205: "Faísca Veloz",
    206: "Fortaleza Viva", 207: "Caldeira Arcana", 208: "Coração de Ferro", 209: "Armadilha Perfeita",
    210: "Totem de Bronze", 211: "Compasso de Aço",
    303: "Revoada", 304: "Caça Cercada", 305: "Vento de Duas Pontas", 306: "Tiro Sobre o Escudo",
    307: "Chuva de Brasas", 308: "Estrela-Guia", 309: "Silêncio na Mata", 310: "Olho do Falcão",
    311: "Flecha Parada",
    404: "Floresta de Lanças", 405: "Dança das Lanças", 406: "Linha Inquebrável", 407: "Gêiser de Fogo",
    408: "Lança da Fé", 409: "Espinho Oculto", 410: "Raiz do Mundo", 411: "Passo do Tigre",
    505: "Duas Auroras", 506: "Vanguarda Dourada", 507: "Cometa", 508: "Canto da Manhã",
    509: "Lua e Sol", 510: "Vento dos Ancestrais", 511: "Ritmo da Tempestade",
    606: "Irmãos de Escudo", 607: "Espada Rúnica", 608: "Juramento de Luz", 609: "Escudo e Sombra",
    610: "Guardião dos Espíritos", 611: "Montanha Serena",
    707: "Tempestade Arcana", 708: "Aurora Boreal", 709: "Fogo-Fátuo", 710: "Eclipse", 711: "Centelha Interior",
    808: "Coro Celeste", 809: "Luz na Névoa", 810: "Céu e Terra", 811: "Sopro da Vida",
    909: "Sem Rastro", 910: "Pacto das Sombras", 911: "Golpe Mudo",
    1010: "Roda dos Espíritos", 1011: "Tambor da Terra",
    1111: "Espelho d'Água",
}
AQUI = os.path.dirname(os.path.abspath(__file__))


def simples(t):
    return unicodedata.normalize("NFD", t).encode("ascii", "ignore").decode()


def main():
    esperado = {a * 100 + b for a in range(1, 12) for b in range(a, 12)}
    assert set(NOMES) == esperado, esperado ^ set(NOMES)
    assert len(set(NOMES.values())) == 66
    h = ["// Made by tools/elos/gerar.py: do not change by hand. The names without accents are for the server's announcements.",
         "#pragma once", "", "struct sELO_NAME { short id; const char *name; };",
         "// in the order of Elo_Index (EloConta.h)", "static const sELO_NAME EloName[66] = {"]
    h += [f'\t{{ {i} , "{simples(NOMES[i])}" }} ,' for i in sorted(NOMES)]
    h += ["};", "// what the half of each class is worth, in the order of the game's classes", "static const short EloBase[12] = { 0"
          + "".join(f" , {v}" for _, _, v in CLASSES) + " };", ""]
    p = os.path.join(AQUI, "../../[project]/src/SrcServer/ElosTabela.h")
    open(p, "w", encoding="ascii", newline="\n").write("\n".join(h))
    if len(sys.argv) < 2:
        return print("so o servidor: falta a pasta do site")
    js = os.path.join(sys.argv[1], "src/game-page-site/elos.js")
    s = open(js, encoding="utf-8").read()
    corpo = "".join(f"    {i}: {json.dumps(NOMES[i], ensure_ascii=False)},\n" for i in sorted(NOMES))
    classes = "".join(f"    {json.dumps([n, k, v], ensure_ascii=False)},\n" for n, k, v in CLASSES)
    novo = f"  // ELOS (tools/elos/gerar.py, no repositorio do jogo)\n  var HALVES = [\n    null,\n{classes}  ];\n  var NAMES = {{\n{corpo}  }};\n  // /ELOS"
    s, n = re.subn(r"  // ELOS .*?\n  // /ELOS", lambda _: novo, s, flags=re.S)
    assert n == 1, "faltam as marcas ELOS em elos.js"
    open(js, "w", encoding="utf-8", newline="\n").write(s)


main()
