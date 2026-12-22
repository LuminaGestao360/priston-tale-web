"""Nomes em portugues do mapa-mundi (Map.bmp, a primeira tela de carregamento do jogo).

Coordenadas na imagem original (1920x1280); x, y = centro do texto; larg = largura maxima.
"""

UNCIAL = "uncial-antiqua-latin-400-normal.ttf"
VERDE = (22, 62, 26)

# plaquinhas creme: centro, largura da placa, nome
PLACAS = [
    (1198, 85, 158, "Portal"), (1407, 116, 206, "Mestre de Clã"), (1673, 83, 200, "Mestre de Magia"),
    (1177, 187, 110, "Aging"), (1726, 202, 110, "Loja"), (1036, 284, 184, "Loja de Magia"),
    (1359, 284, 160, "Armazém"), (1793, 310, 175, "Loja de Poções"), (1575, 393, 160, "Portal"),
    (441, 381, 184, "Loja de Magia"), (264, 608, 114, "Loja"), (521, 621, 178, "Loja de Poções"),
    (104, 906, 150, "Mix"), (273, 975, 158, "Armazém"), (487, 931, 134, "Loja"),
    (460, 1090, 208, "Mestre de Clã"), (717, 1106, 200, "Mestre de Magia"), (130, 1152, 110, "Loja"),
    (495, 1165, 230, "Prisão do Wolverine"), (248, 1227, 174, "Loja de Poções"), (483, 1229, 158, "Portal"),
    (1677, 849, 200, "Templo Maldito"), (1763, 941, 110, "Loja"), (1477, 1071, 158, "Portal"),
    (1492, 1143, 184, "Loja de Magia"), (1814, 1201, 174, "Loja de Poções"),
]

MAPA = [
    dict(apaga=[(cx - larg // 2 + 11, cy - 15, cx + larg // 2 - 11, cy + 17)], x=cx, y=cy, corpo=31,
         larg=larg - 34, texto=nome)
    for cx, cy, larg, nome in PLACAS
] + [
    dict(apaga=[(725, 60, 865, 98)], claro=True, folga=4, x=795, y=78, corpo=29, texto="Portal",
         cor=(240, 232, 205), contorno=(20, 14, 8), larg_contorno=2),
    dict(apaga=[(820, 212, 924, 272)], claro=True, folga=4, x=873, y=241, corpo=29, texto="Salto\nRadical",
         cor=(244, 220, 96), contorno=(20, 14, 8), larg_contorno=2),
    dict(apaga=[(592, 210, 700, 244)], x=647, y=226, corpo=27, texto="Iniciantes"),
    dict(apaga=[(718, 324, 864, 378)], x=792, y=350, corpo=26, passo=26, larg=146, texto="Floresta\nde Outono",
         fonte=UNCIAL, cor=VERDE),
    dict(apaga=[(612, 368, 696, 428)], x=652, y=397, corpo=28, texto="Portal"),
    dict(apaga=[(792, 440, 880, 494)], x=838, y=467, corpo=27, passo=22, texto="Caverna\ndas Abelhas"),
    dict(apaga=[(950, 494, 1076, 528)], x=1010, y=511, corpo=28, texto="Ferreiro"),
    dict(apaga=[(655, 566, 734, 598), (672, 594, 734, 624)], x=694, y=597, corpo=28, texto="Portal"),
    dict(apaga=[(786, 600, 870, 634)], x=828, y=616, corpo=25, larg=86, texto="Ruínas", fonte=UNCIAL, cor=VERDE),
    dict(apaga=[(962, 660, 1064, 714)], x=1014, y=687, corpo=28, passo=23, texto="Prisão\nAntiga"),
    dict(apaga=[(1236, 676, 1298, 704), (1252, 700, 1312, 732)], x=1268, y=702, corpo=28, texto="Portal"),
    dict(apaga=[(1076, 790, 1220, 822)], x=1147, y=806, corpo=27, texto="Deserto", fonte=UNCIAL, cor=VERDE),
    dict(apaga=[(784, 802, 893, 852)], x=838, y=826, corpo=26, passo=21, texto="Refúgio dos\nAntigos"),
    dict(apaga=[(650, 830, 730, 878)], x=690, y=853, corpo=27, passo=22, texto="Colina\nGoblin"),
    dict(apaga=[(464, 842, 580, 894)], x=511, y=868, corpo=25, passo=22, texto="Caverna dos\nCogumelos"),
    dict(apaga=[(764, 876, 908, 906)], x=836, y=890, corpo=26, texto="Floresta", fonte=UNCIAL, cor=VERDE),
    dict(apaga=[(838, 912, 938, 946)], x=890, y=928, corpo=27, texto="Iniciantes"),
    dict(apaga=[(572, 940, 684, 968), (572, 964, 726, 996)], x=628, y=968, corpo=25, passo=23,
         texto="Evolução do\nWolverine"),
    dict(apaga=[(1054, 842, 1122, 870), (1054, 864, 1200, 898)], x=1108, y=868, corpo=26, passo=22,
         texto="Palco da\nAmizade"),
    dict(apaga=[(796, 1217, 1118, 1274)], folga=6, traco=21, x=958, y=1246, corpo=54, larg=330,
         texto="Terra de Priston", cor=(52, 38, 28), contorno=(238, 236, 232), larg_contorno=3),
]
