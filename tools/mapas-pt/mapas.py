"""Palavras do mapa grande (data/image/GuideMap) em portugues: os 27 mapas e o mapa do mundo.

  python3 tools/mapas-pt/mapas.py <originais> <pasta do eternalpriston> <pasta das fontes> [previas]

<originais>: a pasta GuideMap em ingles, de antes deste trabalho:
  git archive 1127fe8c data/image/GuideMap | tar x -C /tmp/ingles   ->   /tmp/ingles/data/image/GuideMap
<pasta das fontes>: caprasimo.ttf (Caprasimo, OFL). Precisa de numpy, pillow e opencv-python-headless.
O pincel e o do site (scripts/arte-pt/pintura.py). Cada linha de MAPAS: tipo, a caixa da palavra em ingles
(x0, y0, x1, y1), o lado em que o nome novo encosta e o texto ('|' = outra linha).
  T titulo do mapa    A caminho para outro mapa (amarelo)    L lugar (escuro com brilho claro)
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
ORIGEM, SITE, FONTES = sys.argv[1:4]
PREVIA = sys.argv[4] if len(sys.argv) > 4 else None
sys.path.insert(0, os.path.join(SITE, 'scripts', 'arte-pt'))
from pintura import Picture, letters, wipe, write, UP  # noqa: E402

DESTINO = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'data', 'image', 'GuideMap')
FONTE = os.path.join(FONTES, 'caprasimo.ttf')
ESTILO = {
    'T': dict(size=13, fill=(252, 246, 208), edge=(8, 6, 4), edge_width=1.6, glow=(8, 6, 4), glow_width=2.2, gain=1.3, spacing=0.35),
    'A': dict(size=12.5, fill=(255, 200, 20), edge=(10, 6, 2), edge_width=1.6, glow=(10, 6, 2), glow_width=2.2, gain=1.3, spacing=0.2),
    'L': dict(size=12, fill=(38, 24, 20), glow=(244, 236, 220), glow_width=3.2, gain=1.35),
}

MAPAS = {
    'de-1X30': '''
T 197 7 312 23 d Terra Esquecida
A 5 22 94 36 e Terra Amaldiçoada
L 111 129 175 158 e Altar do|Sacrifício
L 71 202 160 218 e Torre de Guarda
A 36 300 76 315 d Oásis''',
    'de-2X30': '''
A 146 3 256 19 e Terra Esquecida
T 16 6 69 23 e Oásis
L 63 131 164 147 e Oásis Deserto
L 202 161 265 189 e Vista do|Deserto
L 93 221 180 237 e Altar de Areia''',
    'de-3Y20': '''
T 11 6 113 37 e Campo de Batalha|dos Anciões
A 241 9 317 39 e Terra|Proibida
L 102 75 233 93 m Laboratório dos Anciões
L 94 179 230 209 e Destroços da|Arma Ancestral
A 265 238 317 271 d Templo|Maldito''',
    'de-4Y30': '''
T 9 7 130 23 e Terra Proibida
A 253 25 317 56 d Trilhos|do Caos
L 87 109 195 127 e Estrada Proibida
L 102 205 160 222 e Fortaleza
A 84 274 180 304 e Campo de Batalha|dos Anciões''',
    'de-NVY40': '''
T 205 6 310 23 d Navisko
A 2 112 63 139 e Terra|Esquecida
A 235 110 317 138 d Campo de Batalha|dos Anciões
L 88 134 161 151 e Ferreiro
L 5 219 77 247 e Loja de|Magia
L 91 226 147 243 e Poções''',
    'dun': '''
T 101 64 155 95 e Templo|Maldito
T 233 93 310 122 d Caverna dos|Cogumelos
T 53 142 121 174 e Prisão|Antiga
T 212 188 313 203 d Santuário Sombrio
T 163 224 259 239 e Covil de Kelvezu
T 9 237 110 252 e Caverna das Abelhas
L 149 268 315 304 e Esta área não tem|mapa-guia.''',
    'fallfore-1X70': '''
T 8 7 139 22 e Estrada do Vento
L 242 132 303 161 d Acampamento|da Coragem
L 260 185 307 202 d Naufrágio
L 141 216 208 242 m Clareira|da Floresta
L 42 219 112 246 e Jardim de|Alecrim
A 155 300 300 318 e Vale da Tranquilidade''',
    'fallfore-2X10': '''
T 8 7 163 24 e Vale da Tranquilidade
A 226 3 291 34 e Estrada|do Vento
L 77 60 160 78 e Zona de Cristal
L 116 128 167 145 m Moinho
L 147 180 214 210 e Pedra|Guardiã
A 128 300 259 318 e Terra do Crepúsculo''',
    'fallfore-3X5': '''
T 13 5 144 21 e Terra do Crepúsculo
A 184 4 253 32 e Vale da|Tranquilidade
L 219 131 298 158 e Ruínas do|Crepúsculo
L 127 176 180 202 e Abrigo|da Vida
L 118 232 187 249 m Vendedora
A 17 239 99 260 e Caverna das|Abelhas
A 75 288 143 317 d Floresta dos|Espíritos''',
    'fallfore-4X30': '''
A 78 3 134 33 e Terra do|Crepúsculo
T 168 7 318 23 d Floresta dos Espíritos
L 76 141 142 169 e Bosque das|Corujas
L 151 171 213 199 e Lar dos|Espíritos
A 202 297 309 315 m Vila Ruinen''',
    'fore-1X20': '''
T 7 7 156 21 e Jardim da Liberdade
A 215 3 304 35 e Refúgio dos|Anciões
L 227 77 314 93 d Observatório
A 4 135 65 167 e Floresta|de Bambu
L 165 144 271 161 e Espelho do Vento
L 56 191 122 208 e Passarela''',
    'fore-2Y-5': '''
T 8 7 123 22 e Floresta de Bambu
L 190 32 263 49 e Cemitério
A 253 51 317 80 d Jardim da|Liberdade
A 4 78 55 110 e Floresta|Acácia
L 113 141 188 169 e Portão|do Céu
L 237 219 281 236 e Cabana
L 73 233 149 250 e Quebra-Vento''',
    'fore-3X2Y20': '''
T 10 7 111 22 e Floresta Acácia
A 66 89 134 118 e Caverna dos|Cogumelos
L 155 104 225 120 m Vendedor
A 266 131 319 160 d Floresta|de Bambu
L 225 170 296 187 d Colina dos Goblins
L 12 225 89 241 e Areia Branca''',
    'greedy_x-15y-28': '''
T 11 9 107 26 e Lago da Ganância
L 212 85 275 119 e Margem das|Bétulas
L 88 101 126 119 e Balsa
L 180 173 270 191 e Rua da Memória
A 6 177 111 194 e Vila Ruinen''',
    'ice1_X40Y3': '''
T 8 8 124 26 e Vale de Gallubia
A 186 34 319 51 d Santuário Congelado
L 137 47 206 64 e Vale de Gelo
L 148 139 212 158 e Colina do Vento
L 245 174 305 193 d Campo de Gelo''',
    'ice2_X0Y0': '''
T 10 7 144 23 e Santuário Congelado
L 142 88 236 105 e Altar Abençoado
L 52 151 128 169 e Mar de Névoa
L 220 181 310 198 d Colina de Awell
L 118 219 267 237 e Encruzilhada do Desespero
A 27 262 135 278 e Vale de Gallubia''',
    'iron-1X40': '''
T 9 6 140 23 e Trilhos do Caos
L 204 96 299 114 e Lago da Morte
L 20 130 109 148 e Terraço de Aço
L 226 239 296 257 e Buraco Negro
A 5 292 80 319 e Terra|Proibida
L 85 287 215 314 e Destroços da Arma|da Destruição''',
    'iron2X-15Y14': '''
T 13 10 131 25 e Coração de Perum
L 219 109 318 125 d Ferrovia Esquecida
L 84 162 169 178 e Coração de Perum
L 59 236 122 252 e Rio Seco
A 194 260 317 278 d Trilhos do Caos''',
    'lost-1t_x0_y0': '''
T 14 8 123 23 e Ilha Perdida
A 210 24 296 41 e Templo Perdido
L 197 98 233 116 e Cais
L 101 150 205 167 e Planalto das Cinzas
L 75 231 193 250 m Praia Tranquila
A 94 269 187 288 m Mar do Abismo''',
    'lost-2_x0_y0': '''
T 14 8 107 25 e Templo Perdido
L 118 66 206 84 m Templo da Lua
L 168 161 258 179 e Torre Eterna
L 203 252 294 270 d Colina Esquecida
A 79 279 181 293 d Ilha Perdida''',
    'Ruin-1X10': '''
T 12 7 107 35 e Refúgio dos|Anciões
A 142 3 261 19 e Castelo dos Perdidos
L 75 109 159 135 e Túmulo dos|Anciões
L 208 167 297 195 e Campo de Batalha|dos Anciões
L 27 209 138 225 e Castelo em Ruínas
A 95 300 232 316 d Jardim da Liberdade''',
    'Ruin-2X0': '''
T 12 7 141 22 e Castelo dos Perdidos
A 179 3 285 20 e Vila Ruinen
L 181 154 268 184 e Cidade dos|Anciões
A 113 300 271 317 e Refúgio dos Anciões''',
    'Ruin-3Y10': '''
A 11 3 77 20 d Floresta dos
A 11 21 85 36 e Espíritos
T 198 6 311 23 d Vila Ruinen
L 102 70 159 86 e Poções
L 22 83 100 99 d Ferreiro
L 109 90 218 107 e Loja de Magia
L 105 145 184 171 e Ruínas das|Trevas
L 196 163 313 179 d Escavação de Fósseis
A 49 296 168 318 e Castelo dos|Perdidos
A 223 303 317 317 d Terra Amaldiçoada''',
    'Ruin-4X40': '''
T 214 7 309 22 d Terra Amaldiçoada
A 17 23 122 40 e Vila Ruinen
L 86 84 146 112 e Templo|Deserto
A 217 111 279 143 e Prisão|Antiga
L 120 200 189 229 e Vale das|Trevas
A 156 300 266 317 e Terra Esquecida''',
    'town_PLX-40Y-36': '''
T 14 8 102 24 e Pillai
L 202 94 279 111 e Mestre de Clã
L 73 97 155 114 d Mestre de Force
L 10 116 122 132 e Mestre do Aging
L 105 152 212 179 e Distribuidor|de Itens
L 218 150 306 177 e Academia|de Magia
L 39 183 116 200 d Armazém
L 209 201 283 217 e Ferreiro
L 35 226 108 253 e Loja de|Magia
L 228 239 285 256 e Poções
A 19 297 142 316 d Estrada do Vento''',
    'town_RicaX-88Y-77': '''
T 12 6 124 22 e Ricarten
A 228 3 296 30 e Jardim da|Liberdade
L 23 61 92 90 e Mestre|do Mix
L 54 109 128 125 m Armazém
L 7 143 81 160 d Ferreiro
L 22 173 77 190 d Poções
L 186 119 301 144 e Distribuidor|de Itens
L 219 153 294 169 e Ferreiro
L 134 176 210 192 m Mestre de Clã
L 195 224 279 242 e Mestre de Habilidades''',
    'yuraX15Y-22': '''
T 10 12 115 31 e Eura
L 94 167 142 183 e Poções
L 33 213 96 239 d Armazém
L 138 216 210 233 e Mestre de Force
A 206 186 317 202 d Coração de Perum''',
}

# mapa do mundo (_AFull.bmp): cada nome tem tambem uma imagem acesa do mesmo tamanho, que o jogo poe por cima.
# arquivo: x, y no mapa do mundo (StageInfo.dat), nome
MUNDO = {
    '_Dcavet': (358, 297, 'Santuário|Sombrio'), '_dunt': (542, 288, 'Prisão|Antiga'), '_Mcavet': (366, 191, 'Cav. das Abelhas'),
    '_sint': (692, 417, 'Templo|Maldito'), '_Tcavet': (363, 379, 'Caverna dos|Cogumelos'), 'de-1t': (559, 371, 'Terra|Esquecida'),
    'de-2t': (642, 462, 'Oásis'), 'de-3t': (675, 364, 'Campo de Bat.|dos Anciões'), 'de-4t': (659, 308, 'Terra|Proibida'),
    'fallfore-1t': (399, 84, 'Estrada do Vento'), 'fallfore-2t': (396, 127, 'Vale da|Tranquilidade'),
    'fallfore-3t': (487, 174, 'Terra do|Crepúsculo'), 'fallfore-4t': (533, 215, 'Floresta dos|Espíritos'),
    'fore-1t': (502, 444, 'Jardim da|Liberdade'), 'fore-2t': (420, 460, 'Floresta|de Bambu'), 'fore-3t': (390, 421, 'Floresta|Acácia'),
    'greedy_x565y267': (567, 268, 'Lago da Ganância'), 'ice1-x655y166': (651, 171, 'Vale de Gallubia'),
    'ice1_x650y171': (651, 171, 'Vale de Gallubia'), 'ice2-x712y97': (724, 92, 'Santuário|Congelado'),
    'iron-1t': (742, 237, 'Trilhos|do Caos'), 'iron-2t': (628, 247, 'Coração de Perum'), 'iron_2t': (628, 247, 'Coração de Perum'),
    'Lost-1t': (599, 533, 'Ilha Perdida'), 'lost-2_x579y478': (597, 489, 'Templo Perdido'), 'Ruin-1t': (470, 390, 'Refúgio dos|Anciões'),
    'Ruin-2t': (451, 331, 'Castelo dos|Perdidos'), 'Ruin-3t': (451, 265, 'Vila|Ruinen'), 'Ruin-4t': (530, 325, 'Terra Amaldiçoada'),
}


class Corte:
    """Um pedaco de uma Picture, para pintar so nele."""

    def __init__(self, foto, x, y, w, h):
        self.px, self.w, self.h, self.tga = foto.px[y:y + h, x:x + w], w, h, False


def abre(nome):
    return Picture(os.path.join(ORIGEM, nome + '.bmp'))


def grava(nome, foto):
    # o contorno preto das palavras antigas conta como furo na figura: onde o fundo entrou, deixa de ser
    foto.px[..., 3] = np.where(foto.px[..., :3].any(axis=2), 255, 0)
    caminho = os.path.join(DESTINO, nome + '.bmp')
    with open(caminho, 'wb') as f:
        f.write(foto.bytes())
    if PREVIA:
        Picture(caminho).image().convert('RGB').save(os.path.join(PREVIA, nome + '.png'))


def nome_no_mapa(foto, tipo, caixa, lado, texto):
    x0, y0, x1, y1 = caixa
    linhas, estilo = texto.split('|'), dict(ESTILO[tipo])
    passo = 13 if len(linhas) > 1 else 0
    for i, linha in enumerate(linhas):
        _, esq, dir_, _ = letters(linha, FONTE, estilo['size'], estilo.get('spacing', 0))
        largura = (dir_ - esq) / UP + 1
        a, b = {'e': (x0 + 3, x0 + 3 + largura), 'd': (x1 - 3 - largura, x1 - 3),
                'm': ((x0 + x1 - largura) / 2, (x0 + x1 + largura) / 2)}[lado]
        meio = (y0 + y1) / 2 + (i - (len(linhas) - 1) / 2) * passo
        write(foto, (int(max(4, a)), round(meio - 7), int(min(foto.w - 3, b)), round(meio + 7)), linha, FONTE,
              align={'e': 'left', 'd': 'right', 'm': 'center'}[lado], **estilo)


def main():
    for nome, tabela in MAPAS.items():
        foto = abre(nome)
        itens = [linha.split(' ', 6) for linha in tabela.strip().split('\n')]
        for item in itens:
            wipe(foto, tuple(map(int, item[1:5])), whole=True)
        for item in itens:
            nome_no_mapa(foto, item[0], tuple(map(int, item[1:5])), item[5], item[6])
        grava(nome, foto)

    mundo, feitos = abre('_AFull'), set()
    for nome, (x, y, texto) in MUNDO.items():
        aceso = abre(nome)
        cores = [(aceso, (244, 232, 206))]
        if (x, y) not in feitos:
            feitos.add((x, y))
            wipe(mundo, (x - 1, y - 1, x + aceso.w + 1, y + aceso.h + 1), whole=True)
            cores.append((Corte(mundo, x, y, aceso.w, aceso.h), (166, 152, 134)))
        limpo = mundo.px[y:y + aceso.h, x:x + aceso.w].copy() if len(cores) > 1 else aceso_limpo
        aceso_limpo = limpo
        aceso.px[:] = limpo
        linhas = texto.split('|')
        for foto, cor in cores:
            alto = foto.h / len(linhas)
            for i, linha in enumerate(linhas):
                write(foto, (1, round(i * alto), foto.w - 1, round((i + 1) * alto)), linha, FONTE, 10.5, cor, align='left',
                      edge=(24, 18, 12), edge_width=1, gain=1.35)
        grava(nome, aceso)
    grava('_AFull', mundo)
    for nome in ('exit_1', 'exit_2'):
        foto = abre(nome)
        cor = (178, 172, 160) if nome == 'exit_1' else (255, 226, 160)
        wipe(foto, (8, 8, 54, 23), whole=True)
        write(foto, (6, 8, 56, 23), 'Fechar', FONTE, 12.5, cor, edge=(28, 18, 12), edge_width=1.2, gain=1.35, spacing=0.3)
        grava(nome, foto)


if __name__ == '__main__':
    main()
