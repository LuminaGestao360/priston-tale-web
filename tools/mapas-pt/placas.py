"""Plaquinhas com o nome do lugar, em cima do minimapa (data/Field/Title), em portugues.

  python3 tools/mapas-pt/placas.py <pasta do eternalpriston> <pasta das fontes> [previa.png]

Desenha a moldura verde do proprio jogo na largura do nome e escreve por cima, com o pincel do site
(scripts/arte-pt/pintura.py). Os nomes sao os da Jornada; NJ+ e o Novo Jogo+, como na lista do Teleport Core.
<pasta das fontes>: young.ttf (Young Serif, OFL). Precisa de numpy, pillow e opencv-python-headless.
Depois: [project]/src/web/manifest_add.py e a lista do site (LEIA em traducao.md).
"""
import os
import sys

import numpy as np

SITE, FONTES = sys.argv[1], sys.argv[2]
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(SITE, 'scripts', 'arte-pt'))
from pintura import Picture, letters, write, UP  # noqa: E402

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'data', 'Field', 'Title')
FONTE = os.path.join(FONTES, 'young.ttf')
NOMES = {
    'fore-1t': 'Jardim da Liberdade', 'fore-2t': 'Floresta de Bambu', 'fore-3t': 'Floresta Acácia',
    'ruin-1t': 'Terra Amaldiçoada', 'ruin-2t': 'Vila Ruinen', 'ruin-3t': 'Castelo dos Perdidos',
    'ruin-4t': 'Refúgio dos Anciões', 'forever-fall-01t': 'Estrada do Vento',
    'forever-fall-02t': 'Vale da Tranquilidade', 'forever-fall-03t': 'Terra do Crepúsculo',
    'forever-fall-04t': 'Floresta dos Espíritos', 'village-1t': 'Navisko', 'village-2t': 'Ricarten',
    'pilait': 'Pillai', 'de-1t': 'Terra Esquecida', 'de-2t': 'Oásis', 'de-3t': 'Campo de Batalha dos Anciões',
    'de-4t': 'Terra Proibida', 'dun-1t': 'Prisão Antiga 1', 'dun-2t': 'Prisão Antiga 2', 'dun-3t': 'Prisão Antiga 3',
    'dun-4t': 'Templo Maldito 1', 'dun-5t': 'Templo Maldito 2', 'dun-6t': 'Templo Maldito 3',
    'dun-7t': 'Torre Sem Fim 1', 'dun-8t': 'Torre Sem Fim 2', 'dun-9t': 'Torre Sem Fim 3', 'endless_4t': 'Torre Sem Fim 4',
    'Tcavet': 'Caverna dos Cogumelos', 'Mcavet': 'Caverna das Abelhas', 'Dcavet': 'Santuário Sombrio',
    'iron-1t': 'Trilhos do Caos', 'iron-2t': 'Coração de Perum', 'ice1t': 'Vale de Gallubia', 'ice2t': 'Santuário Congelado',
    'ice_urat': 'Eura', 'ura village': 'Eura', 'Greedyt': 'Lago da Ganância', 'boss': 'Covil de Kelvezu',
    'Lostt': 'Ilha Perdida', 'losttemplet': 'Templo Perdido', 'lost-2t': 'Templo Perdido', 'Lost-1t': 'Posto do Caos',
    'Slabt': 'Laboratório Secreto', 'AncientWt': 'Arma Ancestral', 'mine-1t': 'Mina de Gelo', 'SeaAt': 'Mar do Abismo',
    'Stemplet': 'Templo do Abismo', 'HeartOfFiret': 'Coração de Fogo', 'CrystalNestt': 'Ninho de Cristal',
    'LandofNurwnt': 'Terra de Nurwn', 'Obliviont': 'Praia do Esquecimento', 'GhostCastle-1t': 'Castelo Fantasma',
    'R_Groundt': 'Arena dos Rivais', 'sod-1t': 'Bellatra', 'sod-2t': 'Ardor',
    'LL_LLCave1t': 'Ninho dos Lagartos', 'LL_LLCave2t': 'Covil das Feras',
    'LL_LLDungeon1t': 'Salões dos Heróis Esquecidos', 'LL_LLDungeon2t': 'Trono de Eragon',
    'LL_SpritsIslandt': 'Ilha dos Espíritos', 'LL_SpritsIsland2t': 'Ilha dos Espíritos 2',
    'LL_SpritsValleyt': 'Vale dos Espíritos', 'LL_WindForestt': 'Floresta do Vento',
    'LL_WindForest2t': 'Floresta do Vento 2', 'LL_WindVillaget': 'Vila do Vento',
    'o_fore-1t': 'Jardim da Liberdade NJ+', 'o_fore-2t': 'Floresta de Bambu NJ+', 'o_fore-3t': 'Floresta Acácia NJ+',
    'o_ruin-1t': 'Terra Amaldiçoada NJ+', 'o_ruin-2t': 'Vila Ruinen NJ+', 'o_ruin-3t': 'Castelo dos Perdidos NJ+',
    'o_ruin-4t': 'Refúgio dos Anciões NJ+', 'o_forever-fall-01t': 'Estrada do Vento NJ+',
    'o_forever-fall-02t': 'Vale da Tranquilidade NJ+', 'o_forever-fall-03t': 'Terra do Crepúsculo NJ+',
    'o_forever-fall-04t': 'Floresta dos Espíritos NJ+', 'o_De-1t': 'Terra Esquecida NJ+', 'o_De-2t': 'Oásis NJ+',
    'o_De-3t': 'Campo de Batalha NJ+', 'o_De-4t': 'Terra Proibida NJ+', 'o_dun-1t': 'Prisão Antiga 1',
    'o_dun-2t': 'Prisão Antiga 2', 'o_dun-3t': 'Prisão Antiga 3', 'o_SeaAt': 'Mar do Abismo', 'o_Stemplet': 'Templo do Abismo',
    'o_village-1t': 'Navisko', 'o_village-2ft': 'Ricarten', 'o_pilait': 'Pillai', 'o_ice_urat': 'Eura',
}
FICAM = {'o_village-2t', 'castlet', 'o_castlet'}     # Sede das Ordens e Bless Castle ja estao certos
FUNDO = (13, 26, 10, 204)
CREME, SOMBRA = (252, 243, 222), (10, 3, 1)


def moldura(modelo, meio):
    """A moldura de Pillai (de x=5 a x=122), encurtada ou esticada para `meio` pontos de cada lado do centro."""
    px = np.zeros((16, 128, 4), np.uint8)
    ponta = 8
    a, b = 64 - meio, 64 + meio
    px[:, a:b] = modelo[:, 64:65]
    px[4:, a:b] = FUNDO
    px[:, a:a + ponta] = modelo[:, 5:5 + ponta]
    px[4:, a + 4:a + ponta] = FUNDO
    px[:, b - ponta:b] = px[:, a:a + ponta][:, ::-1]
    return px


def main():
    arquivos = {os.path.splitext(n)[0]: n for n in os.listdir(DATA)}
    faltam = set(arquivos) - set(NOMES) - FICAM
    if faltam or set(NOMES) - set(arquivos):
        sys.exit('nomes e arquivos nao batem: %s %s' % (faltam, set(NOMES) - set(arquivos)))
    modelo = Picture(os.path.join(DATA, arquivos['castlet'])).px.copy()
    feitas = []
    for chave, nome in NOMES.items():
        caminho = os.path.join(DATA, arquivos[chave])
        foto = Picture(caminho)
        tamanho = 11.5
        while True:
            _, esq, dir_, _ = letters(nome, FONTE, tamanho)
            largura = (dir_ - esq) / UP
            if largura <= 112 or tamanho <= 9.5:
                break
            tamanho -= 0.5
        meio = int(min(63, max(48, largura / 2 + 9)))
        foto.px[:] = moldura(modelo, meio)
        write(foto, (64 - min(meio - 5, 57), 4, 64 + min(meio - 5, 57), 16), nome, FONTE, tamanho, CREME, edge=SOMBRA, edge_width=0.8, gain=1.45,
              dy=-1 if nome[-1].isdigit() else -0.4)     # os numeros desta letra descem
        with open(caminho, 'wb') as f:
            f.write(foto.bytes())
        feitas.append((nome, foto))
    if len(sys.argv) > 3:
        from PIL import Image
        folha = Image.new('RGB', (4 * 400, (len(feitas) + 3) // 4 * 54), (70, 80, 60))
        for i, (_, foto) in enumerate(feitas):
            im = foto.image().resize((384, 48), Image.NEAREST)
            folha.paste(im, (i % 4 * 400, i // 4 * 54), im)
        folha.save(sys.argv[3])
    print('%d placas' % len(feitas))


if __name__ == '__main__':
    main()
