"""Os 15 mapas do Novo Jogo+ (novojogo.md). Cada um e um lugar proprio: forma, tamanho, chao, luz e pecas.
Coordenadas em volta do centro do mapa, em unidades do jogo (um personagem tem uns 50 de altura)."""
import numpy as np

T = {}


def tema(mapa, **k): T[mapa] = dict(k, clima=CLIMA[mapa])


# origem de cada mapa no mundo: uma zona livre, longe dos outros; dois mapas nunca se encostam
ORDEM = ['o_fore-1', 'o_fore-2', 'o_fore-3', 'o_forever-fall-01', 'o_forever-fall-02', 'o_forever-fall-03', 'o_forever-fall-04',
         'o_ruin-4', 'o_ruin-3', 'o_ruin-2', 'o_ruin-1', 'o_de-1', 'o_de-2', 'o_de-3', 'o_de-4']
ORIGEM = {n: (-180224 + 20480 * (i % 5), 73728 + 20480 * (i // 5)) for i, n in enumerate(ORDEM)}

# textura nova: fonte, cor, saturacao propria, ganho, contraste, brasa (cor, celulas, semente, largura)
TEX = {
    'cinza': ('oblivion/seab_beach.bmp', (1.0, .94, .9), .2, .95, 1.6, None),
    'terra_q': ('ruin/kd003.bmp', (.62, .54, .5), .2, .85, 1.5, None),
    'brasa': ('ruin/kd003.bmp', (.5, .42, .4), .1, .7, 1.3, ((1, .42, .08), 15, 3, 4.5)),
    'pedra_q': ('sod/f-bw05.bmp', (.72, .6, .56), .1, .8, 1.5, None),
    'lodo': ('r_ground/rival_b1.bmp', (.72, .74, .5), .3, .8, 1.3, None),
    'lodo2': ('lost/lost_j_huk4.bmp', (.72, .66, .5), .3, .85, 1.4, None),
    'musgo': ('castle/fg_1_03.bmp', (.5, .85, .35), .3, .85, 1.3, None),
    'pedra_v': ('r_ground/rival_sw_stonc03.bmp', (.62, .74, .5), .2, .9, 1.4, None),
    'neve': ('landofnurwn/landofnurwn_tile_b01.bmp', (1.0, 1.06, 1.18), .5, 1.75, 1.6, None),
    'gelo': ('landofnurwn/ltow_ice_02.bmp', (.62, .95, 1.3), .4, 1.3, 1.5, None),
    'neve_s': ('greedy/win_cl_h_002.bmp', (.8, .85, .95), .3, 1.1, 1.3, None),
    'pedra_g': ('mine/mine_n_r_wall.bmp', (.75, .92, 1.15), .5, 1.0, 1.4, None),
    'po': ('oblivion/seabot.bmp', (.95, .95, .92), .1, 1.0, 1.5, None),
    'estrada': ('castle/riy-n002.bmp', (.85, .84, .82), .1, .95, 1.4, None),
    'erva_m': ('oblivion/seab_ss03.bmp', (.72, .74, .62), .2, .9, 1.4, None),
    'pedra_c': ('castle/riy-w035.bmp', (.8, .8, .82), .1, .9, 1.4, None),
    'sangue': ('slab/a_gra01.bmp', (.95, .5, .42), .1, .8, 1.4, None),
    'sangue2': ('ruin/kd003.bmp', (.8, .58, .5), .2, .85, 1.4, None),
    'folhas': ('castle/fg_1_01.bmp', (1.1, .34, .24), .1, .85, 1.5, None),
    'pedra_e': ('slab/a_wall01.bmp', (.85, .42, .4), .3, .8, 1.3, None),
    'vazio': ('cave/db05.bmp', (.72, .5, .95), .4, .85, 1.4, None),
    'vazio2': ('cave/df_1_02.bmp', (.62, .4, 1.0), .3, .8, 1.4, None),
    'runas': ('cave/da01.bmp', (.45, .32, .6), .2, .7, 1.3, ((.72, .3, 1.0), 13, 8, 4.0)),
    'pedra_x': ('sod/mt02.bmp', (.6, .45, .85), .3, .8, 1.5, None),
    'noite': ('r_ground/rival_t1.bmp', (.3, .56, .72), .2, .8, 1.4, None),
    'noite2': ('lost/lost_j_huk2.bmp', (.38, .5, .62), .2, .85, 1.4, None),
    'noite_b': ('castle/fg_1_03.bmp', (.25, .8, .95), .2, .95, 1.5, None),
    'pedra_n': ('sod/wind-bg-01.bmp', (.42, .52, .68), .2, .8, 1.4, None),
    'mar': ('seaa/ocean_bottom_03.bmp', (.4, .72, .85), .3, .8, 1.4, None),
    'mar_l': ('ll/lldungeon1/lay_051.tga', (.45, .8, .9), .3, .95, 1.4, None),
    'areia_m': ('oblivion/seab_bottom.bmp', (.55, .75, .78), .2, .9, 1.4, None),
    'pedra_m': ('seaa/ocean_obston_04.bmp', (.5, .85, 1.05), .4, .85, 1.3, None),
    'peste': ('lost/lost_j_hj4.bmp', (.75, .72, .5), .2, .8, 1.4, None),
    'peste_l': ('castle/riy-n001.bmp', (.72, .72, .6), .1, .9, 1.4, None),
    'peste_m': ('castle/fg_1_03.bmp', (.62, .66, .3), .2, .75, 1.3, None),
    'pedra_p': ('sod/wy_003.bmp', (.72, .72, .58), .2, .8, 1.4, None),
    'guerra': ('iron/ira_1_01.bmp', (.72, .64, .6), .2, .8, 1.4, None),
    'guerra_l': ('ruin/oumruinwall-12.bmp', (.72, .7, .74), .1, .85, 1.4, None),
    'guerra_b': ('iron/irb_1_01.bmp', (.5, .44, .42), .1, .7, 1.4, ((1, .5, .15), 18, 5, 3.0)),
    'pedra_gu': ('ruin/kr-012.bmp', (.62, .62, .7), .1, .8, 1.4, None),
    'osso': ('desert/de003.bmp', (.98, .95, .88), .2, 1.0, 1.6, None),
    'osso2': ('oblivion/seab_beach.bmp', (.8, .74, .66), .2, .85, 1.5, None),
    'osso_v': ('ruin/kd003.bmp', (.48, .5, .42), .1, .75, 1.3, ((.45, 1.0, .5), 12, 21, 3.5)),
    'pedra_o': ('sod/sun_pl.bmp', (.75, .68, .6), .2, .8, 1.4, None),
    'duna': ('desert/de003.bmp', (1.1, .56, .4), .2, 1.05, 1.8, None),
    'obsid': ('sod/f-bw05.bmp', (.42, .3, .34), .1, .6, 1.6, None),
    'duna2': ('desert/de-6.bmp', (.8, .26, .2), .2, .85, 1.6, None),
    'pedra_d': ('desert/stone-34-1.bmp', (.72, .34, .28), .2, .75, 1.5, None),
    'cristal': ('crystalnest/crystalnest_bottom.bmp', (1.0, .92, 1.08), .2, 1.05, 1.5, None),
    'cristal_r': ('cave/da01.bmp', (.75, .6, 1.0), .2, .95, 1.3, ((1.0, .45, .95), 14, 31, 4.0)),
    'cristal_a': ('ice/ica_1_03.bmp', (.95, 1.0, 1.08), .2, 1.15, 1.5, None),
    'pedra_cr': ('crystalnest/crystalnest_icestalagmite_01.bmp', (.75, .72, 1.05), .4, .95, 1.3, None),
    'basalto': ('heartoffire/heartoffire_stona.bmp', (.62, .4, .36), .2, .75, 1.7, None),
    'basalto_b': ('sod/f-bw05.bmp', (.42, .3, .28), .1, .6, 1.5, ((1, .36, .05), 20, 40, 6.0)),
    'cinza_q': ('oblivion/seabot.bmp', (.55, .47, .45), .1, .7, 1.5, None),
    'pedra_l': ('heartoffire/heartoffire_lc_02.bmp', (.95, .42, .32), .6, .8, 1.3, None),
    'abismo': ('sod/wind-bg-01.bmp', (.5, .44, .52), .1, .65, 1.6, None),
    'abismo_l': ('iron/ira_1_02.bmp', (.56, .46, .5), .1, .75, 1.5, None),
    'abismo_r': ('sod/f-bw05.bmp', (.36, .28, .32), .1, .5, 1.5, ((1, .12, .1), 12, 50, 4.5)),
    'pedra_a': ('sod/mt02.bmp', (.5, .4, .5), .1, .6, 1.6, None),
    'l_lava': ('slab/a_lava.bmp', (1.7, .62, .2), .9, 1.35, 1.2, None),
    'l_veneno': ('seaa/ocean_bottom_02.bmp', (.55, 1.5, .25), .1, 1.0, 1.5, None),
    'l_gelo': ('landofnurwn/ltow_ice_02.bmp', (.3, .62, .95), .4, .9, 1.4, None),
    'l_sangue': ('slab/a_lava.bmp', (1.2, .08, .08), .1, .9, 1.0, None),
    'l_noite': ('castle/sea_0.bmp', (.25, .95, 1.2), .3, 1.0, 1.6, None),
    'l_mar': ('ice/sea_0.bmp', (.15, .6, .75), .3, .8, 1.5, None),
    'l_lodo': ('ice/sea_0.bmp', (.5, .55, .2), .1, .7, 1.4, None),
    'l_cristal': ('ice/sea_0.bmp', (.75, .5, 1.5), .2, 1.1, 1.6, None),
}

# Clima de cada mapa: cor que multiplica o mundo, nevoa (cor, densidade por unidade, bancos e rasteira), raios, sol, ceu coberto,
# escuro (0 = dia, 220 = noite fechada, -1 = segue o relogio do jogo) e o que cai ou sobe no ar:
# (quantos, cor, forca, queda por segundo (negativa = sobe), tamanho). gerar.py passa tudo para o cliente (NovoClima.h).
CLIMA = {
    'o_fore-1': dict(tinta=(.95, .82, .78), nevoa=(.34, .24, .22), dens=.00030, banco=.0004, sol=.25, ceu=.88, vento=45, escuro=70, ar=(.32, (1.0, .52, .2), .95, -26, .8)),
    'o_fore-2': dict(tinta=(.90, .96, .82), nevoa=(.25, .33, .17), dens=.00036, banco=.0007, chao=.016, sol=.1, ceu=.92, vento=10, escuro=80, ar=(.22, (.62, 1.0, .32), .8, -9, 1.0)),
    'o_fore-3': dict(tinta=(.86, .94, 1.08), nevoa=(.60, .69, .80), dens=.00026, banco=.0006, sol=.05, ceu=.90, vento=150, escuro=30, ar=(.75, (.96, .98, 1.0), .9, 70, 1.0)),
    'o_forever-fall-01': dict(tinta=(.80, .84, .92), nevoa=(.47, .51, .57), dens=.00044, banco=.0011, chao=.018, sol=.1, ceu=.95, vento=35, escuro=60, ar=(.10, (.8, .86, .95), .5, 6, 1.0)),
    'o_forever-fall-02': dict(tinta=(1.0, .88, .86), nevoa=(.34, .17, .18), dens=.00030, banco=.0004, chao=.008, sol=.3, ceu=.86, vento=40, escuro=50, ar=(.16, (.85, .12, .1), .95, 38, 1.7)),
    'o_forever-fall-03': dict(tinta=(.86, .76, 1.05), nevoa=(.15, .08, .26), dens=.00020, banco=.0002, sol=.0, ceu=.80, vento=8, escuro=110, ar=(.24, (.78, .45, 1.0), .9, -14, 1.0)),
    'o_forever-fall-04': dict(tinta=(.72, .88, 1.08), nevoa=(.06, .13, .21), dens=.00034, chao=.014, sol=.35, ceu=.55, vento=10, escuro=110, ar=(.16, (.4, .92, 1.0), .95, -7, 1.3)),
    'o_ruin-4': dict(tinta=(.66, .90, 1.0), nevoa=(.07, .24, .32), dens=.00044, banco=.0003, sol=.15, ceu=1.0, vento=6, escuro=60, ar=(.18, (.72, .95, 1.0), .55, -42, 1.3)),
    'o_ruin-3': dict(tinta=(.90, .90, .72), nevoa=(.36, .36, .24), dens=.00040, banco=.0008, chao=.018, sol=.1, ceu=.94, vento=18, escuro=70, ar=(.14, (.12, .13, .06), .8, 9, .9)),
    'o_ruin-2': dict(tinta=(.66, .68, .80), nevoa=(.21, .21, .27), dens=.00040, chuva=.9, raio=1.0, sol=0, ceu=1.0, vento=150, escuro=90, ar=(0, (1, 1, 1), 0, 50, 1.0)),
    'o_ruin-1': dict(tinta=(.92, .95, .84), nevoa=(.42, .46, .38), dens=.00026, banco=.0006, chao=.016, sol=.25, ceu=.85, vento=20, escuro=40, ar=(.10, (.5, 1.0, .55), .8, -12, 1.2)),
    'o_de-1': dict(tinta=(1.0, .80, .72), nevoa=(.50, .27, .20), dens=.00022, banco=.0005, sol=.6, ceu=.72, vento=170, escuro=20, ar=(.30, (.9, .45, .3), .6, 26, .7)),
    'o_de-2': dict(tinta=(.94, .88, 1.08), nevoa=(.40, .30, .56), dens=.00020, chao=.008, sol=.3, ceu=.70, vento=8, escuro=70, ar=(.22, (1.0, .7, 1.0), .95, -12, 1.0)),
    'o_de-3': dict(tinta=(1.0, .80, .72), nevoa=(.36, .12, .05), dens=.00028, sol=.1, ceu=.92, vento=40, escuro=80, ar=(.45, (1.0, .45, .1), 1.0, -55, .9)),
    'o_de-4': dict(tinta=(.88, .72, .76), nevoa=(.11, .03, .05), dens=.00026, raio=.8, sol=0, ceu=.94, vento=25, escuro=120, ar=(.28, (1.0, .16, .1), .9, -30, .9)),
}

# ---------------------------------------------------------------------------------------------- 150 a 164
# 1. Jardim da Liberdade: queimou. Cinza, troncos em brasa e um vulcao no fundo do vale.
def d_cinzas(m):
    m.poe(6307, 700, 1350, 1.5, afunda=.03, cor=(.42, .34, .32), raio=150); m.clarao(700, 1350, (1.1, .42, .1), 420)
    m.poe(1006, 3500, -3900, 1.35, afunda=.05); m.clarao(3300, -3500, (1.0, .3, .08), 900)
    m.espalha([1062, 1075, 1075], 26, (-600, -60), (.9, 1.6), cor=(.8, .75, .75), raio=26)
    m.espalha([6318, 6331, 6366, 6335], 46, (-60, 420), (.9, 1.7), cor=(.38, .32, .3))
    m.espalha([6318, 6331, 6323], 34, (-1200, -80), (.8, 1.4), cor=(.4, .33, .31), raio=34)
    m.espalha([1008, 1010, 1087, 994], 22, (-500, 60), (.5, 1.1), cor=(.8, .75, .75), raio=110)
    m.espalha([996, 998, 1072], 26, (-900, -40), (.35, .8), cor=(.7, .62, .6))
    m.espalha([1005, 1012], 9, (-500, -100), (.35, .6), raio=70, brilho=((.9, .3, .07), 260))


tema('o_fore-1', semente=11, nome='Jardim das Cinzas',
     forma=[('s', [(-3000, 2700), (-1700, 1100), (700, 1400), (2100, -100), (800, -1700), (2700, -2600)], 620), ('c', -3000, 2700, 900),
            ('c', 700, 1400, 1150), ('c', 2700, -2600, 1050), ('s', [(2100, -100), (3700, 900)], 520), ('c', 3700, 900, 780), ('s', [(-1700, 1100), (-2300, -900)], 520), ('c', -2300, -1000, 820)],
     buracos=[('c', 1750, 1150, 230), ('c', -2600, -1000, 220), ('c', 2300, -1950, 200)],
     caminhos=[[(-3000, 2700), (-1700, 1100), (700, 1400), (2100, -100), (800, -1700), (2700, -2600)], [(2100, -100), (3700, 900)], [(-1700, 1100), (-2300, -900)]],
     portais=[(-3300, 3050), (3950, 1000), (2800, -3200)], inicio=(-2700, 2350), morros=[(3700, 900, 700, 130), (-2300, -900, 800, -90)],
     ondas=130, montanha=950, corte=.42, nivel=-170, tex=dict(base='cinza', caminho='terra_q', mancha='brasa', pedra='pedra_q', liquido='l_lava'),
     liquido=dict(cor=(1.25, 1.1, 1.0), corre=15), luz=dict(amb=(.5, .44, .43), dif=(.62, .48, .4), dir=(.6, .55, .4), brilho=(1.0, .34, .08), alcance=230), decora=d_cinzas)


# 2. Floresta de Bambu: virou pantano. Agua verde que brilha, cogumelos gigantes e raizes vivas.
def d_pantano(m):
    m.poe(3691, 150, 150, 1.5, cor=(.8, .8, .66), raio=190); m.clarao(150, 150, (.14, .34, .1), 500)
    m.poe(3475, -1900, 1700, 1.4, cor=(.7, .8, .5), raio=170); m.poe(3518, 2100, -1500, 1.6, cor=(.7, .8, .5), raio=190)
    m.espalha([3605, 3633, 3682], 13, (-900, -60), (.7, 1.3), cor=(.9, 1.1, .7), raio=80, brilho=((.08, .3, .16), 300))
    m.espalha([3976, 3936, 3982], 14, (-700, -40), (.7, 1.2), cor=(1, 1.15, .8), raio=70, brilho=((.05, .26, .16), 240))
    m.espalha([4824, 4868, 4962], 20, (-300, 330), (.5, .85), cor=(.55, .68, .42), raio=70)
    m.espalha([6679, 6709, 6764, 6857], 24, (-300, 260), (.6, 1.0), cor=(.5, .72, .35), raio=45)
    m.espalha([3492, 3496, 3519], 26, (-500, 100), (.6, 1.3), cor=(.65, .75, .45), raio=30)
    m.espalha([1948, 1953, 1981, 1992], 20, (-300, 120), (.4, .9), cor=(.8, .9, .6), raio=130)
    m.espalha([2039, 2080, 2061, 1756], 60, (-160, -10), (.7, 1.3), cor=(.7, .9, .4), junto=1, folga=10)


tema('o_fore-2', semente=22, nome='Pantano Toxico',
     forma=[('c', 0, 0, 2300), ('c', -2300, 1500, 1500), ('c', 2300, -1500, 1500), ('c', 1900, 1900, 1200), ('c', -1700, -1900, 1200)],
     buracos=[('c', -1000, 900, 420), ('c', 950, 700, 520), ('c', 600, -1100, 480), ('c', -1150, -700, 520), ('c', 2350, -400, 420), ('c', -2500, 400, 380), ('c', 0, 2000, 520), ('c', -200, -2100, 500), ('c', 2600, 900, 330)],
     caminhos=[[(-2900, 2000), (-1900, 1200), (0, 0), (1700, -1000), (2900, -2000)], [(0, 0), (900, 1500), (2000, 2100)], [(0, 0), (-700, -1300), (-1800, -2100)]],
     portais=[(-3200, 2250), (3250, -2250)], inicio=(-2650, 1750), ondas=60, miudo=34, montanha=620, corte=.62, nivel=-62, fundo=150, beira=200, torto=1000,
     tex=dict(base='lodo', caminho='lodo2', mancha='musgo', pedra='pedra_v', liquido='l_veneno'), liquido=dict(cor=(1, 1, 1), corre=15, transp=.12),
     luz=dict(amb=(.46, .48, .42), dif=(.5, .5, .38), dir=(.3, .8, -.4), brilho=(.12, .34, .05), alcance=200), decora=d_pantano)


# 3. Floresta Acacia: inverno eterno. Um lago congelado cercado de picos, com estatuas presas no gelo.
def d_inverno(m):
    m.poe(3513, 300, -200, 2.6, afunda=.02, cor=(.9, 1.0, 1.1), raio=150); m.clarao(300, -200, (.2, .5, .8), 600)
    for k, (x, z) in enumerate([(-600, 700), (1200, 700), (-600, -1100), (1200, -1100)]): m.poe(1639, x, z, 1.5, giro=k * 1.6, afunda=.06, raio=110); m.clarao(x, z, (.12, .42, .55), 360)
    m.espalha([1467, 1468, 1470, 1475, 1590, 1656], 16, (380, 800), (.8, 1.3), afunda=.12, junto=1)
    m.espalha([3300, 3363, 3469, 3381], 70, (-520, 330), (.7, 1.5), cor=(.85, .95, 1.1), raio=26)
    m.espalha([3327, 3332, 3349, 3359, 3342], 44, (-400, 350), (.8, 1.3), cor=(.85, .95, 1.1), raio=22)
    m.espalha([1564, 1634, 1638, 1653, 1480], 30, (-900, -40), (.6, 1.5), raio=50, brilho=((.06, .28, .38), 260))
    m.espalha([3435, 3441, 3169, 3189], 22, (-900, -60), (.5, 1.1), raio=70)
    m.espalha([2015, 2145, 2185, 2131], 30, (-900, -100), (.8, 1.3), cor=(.9, 1, 1.15), raio=14)
    m.poe(3418, -3300, 1500, 1.5, cor=(.9, 1, 1.15), raio=150); m.poe(3418, 3500, -2300, 1.5, cor=(.9, 1, 1.15), raio=150)


tema('o_fore-3', semente=33, nome='Inverno Eterno',
     forma=[('c', 300, -200, 2300), ('s', [(300, -200), (-2600, 1300), (-4100, 2300)], 640), ('c', -4100, 2300, 850), ('s', [(300, -200), (3400, -1900)], 640), ('c', 3600, -2100, 1000), ('s', [(300, 1200), (1500, 3100)], 520), ('c', 1600, 3200, 820)],
     caminhos=[[(-4100, 2300), (-2600, 1300), (-1300, 300), (-900, -1300), (700, -2000), (2000, -1200), (3600, -2100)], [(-1300, 300), (0, 1500), (1600, 3200)]],
     portais=[(-4450, 2550), (4050, -2450), (1850, 3600)], inicio=(-3850, 2100), ondas=110, montanha=1350, corte=.2, nivel=-420, fundo=200,
     plano=[(300, -200, 1500, -40)], gelo=(300, -200, 1300), morros=[(1600, 3200, 800, 220), (3600, -2100, 900, 160)],
     tex=dict(base='neve', caminho='neve_s', mancha='gelo', pedra='pedra_g', liquido='l_gelo'), liquido=dict(cor=(1, 1, 1), corre=0),
     luz=dict(amb=(.56, .64, .78), dif=(.42, .46, .52), dir=(-.5, .7, .4)), decora=d_inverno)


# 4. Estrada do Vento: a Estrada dos Mortos. Uma reta comprida, com lapides, lampioes e o vazio dos dois lados.
def d_mortos(m):
    for k in range(-9, 10):
        for l in (-1, 1): m.poe(2943 if k % 3 else 2953, k * 560 + 60, m.eixo(k * 560) + l * 230, 1.0, giro=(0 if l > 0 else 3.14), cor=(.95, 1, 1.05), raio=40)
    m.espalha([3968, 3948, 3730, 3798], 90, (-420, -30), (.6, 1.1), cor=(.8, .85, .9), junto=1, folga=20)
    m.espalha([2015, 2022, 2079, 2131, 2145, 2185, 2240, 2090], 90, (-420, 160), (.9, 1.8), cor=(.9, .95, 1.05), raio=16)
    m.espalha([5027, 5366, 5334, 5407], 26, (-420, 100), (.9, 1.5), cor=(.8, .85, .95), raio=30)
    m.espalha([6050], 7, (-420, -120), (1.0, 1.6), cor=(.8, .85, .95), raio=120, brilho=((.2, .35, .5), 330))
    m.espalha([363, 367, 535, 606, 629, 467], 60, (-420, -20), (.7, 1.2), cor=(.75, .8, .88))
    m.poe(3513, 5500, m.eixo(5500) + 40, 2.2, cor=(.8, .85, .95), raio=130)


tema('o_forever-fall-01', semente=44, nome='Estrada dos Mortos',
     forma=[('s', [(-5700, 200), (-2800, -500), (0, 300), (2800, -400), (5500, 200)], 560), ('c', -2800, -900, 760), ('c', 1200, 800, 700), ('c', 5500, 200, 900), ('c', -5700, 200, 700)],
     caminhos=[[(-5700, 200), (-2800, -500), (0, 300), (2800, -400), (5500, 200)]], portais=[(-6050, 250), (6000, 100)], inicio=(-5350, 150), torto=300,
     ondas=70, montanha=520, corte=.66, nivel=-1100, fundo=700, beira=330, no_liquido=1, ate=900,
     tex=dict(base='po', caminho='estrada', mancha='erva_m', pedra='pedra_c', liquido=None),
     luz=dict(amb=(.5, .54, .62), dif=(.44, .48, .54), dir=(.2, .8, .5)), decora=d_mortos)


# 5. Vale da Tranquilidade: o Vale Escarlate. Rio de sangue, folhas vermelhas e dragoes de pedra.
def d_escarlate(m):
    m.poe(5764, 200, -2350, 1.0, cor=(.75, .5, .48), raio=330); m.poe(5779, -2900, 2600, 1.0, cor=(.75, .5, .48), raio=230)
    m.espalha([5572, 5573, 5657, 5696, 5787, 5695, 6198], 60, (-330, 300), (.7, 1.3), cor=(.85, .72, .72), raio=38)
    m.espalha([5720, 5798, 6307, 6331], 26, (-600, -60), (.7, 1.1), cor=(.62, .4, .38), raio=45)
    m.espalha([882], 10, (-300, 100), (1.0, 1.8), raio=230)
    m.espalha([996, 998, 1072, 997], 34, (-700, -30), (.4, .9), cor=(1, .8, .8), raio=60)
    m.espalha([4559, 4560], 12, (-700, -100), (.7, 1.2), cor=(.9, .6, .6), raio=70, brilho=((.3, .04, .04), 260))
    m.espalha([6162, 6299, 5941], 12, (-400, 200), (.7, 1.1), cor=(1.1, .35, .4), raio=36)


tema('o_forever-fall-02', semente=55, nome='Vale Escarlate',
     forma=[('s', [(-3400, 2800), (-1700, 900), (200, -100), (2000, 1300), (3500, 2900)], 900), ('s', [(200, -100), (200, -2700)], 900), ('c', 200, -2800, 1200), ('c', -3300, 2700, 1000), ('c', 3400, 2800, 1000)],
     buracos=[('s', [(-3900, 1100), (-1500, 200), (900, 700), (2300, 2300), (2500, 4300)], 120), ('s', [(900, 700), (700, -1200), (-900, -3300)], 110)],
     pontes=[([(-1900, 1000), (-900, -300)], 150), ([(100, 900), (300, -100)], 150), ([(200, -1300), (1000, -1500)], 140), ([(2900, 2100), (1700, 2900)], 140), ([(1900, 900), (900, 1300)], 140)],
     caminhos=[[(-3300, 2700), (-1900, 1000), (-900, -300), (300, -100), (200, -1300), (1000, -1500), (200, -2800)], [(300, -100), (100, 900), (900, 1300), (1900, 900), (2900, 2100), (3400, 2800)]],
     portais=[(-3650, 3100), (3750, 3200), (200, -3650)], inicio=(-3050, 2350), torto=350, ondas=110, montanha=900, corte=.18, nivel=-95, fundo=130, beira=150,
     tex=dict(base='sangue2', caminho='sangue', mancha='folhas', pedra='pedra_e', liquido='l_sangue'), liquido=dict(cor=(1, 1, 1), corre=15, transp=.05),
     luz=dict(amb=(.5, .46, .5), dif=(.62, .5, .44), dir=(-.6, .55, .3), brilho=(.3, .02, .02), alcance=160), decora=d_escarlate)


# 6. Terra do Crepusculo: o Eclipse. Ilhas partidas no vazio, ligadas por espinhas de pedra.
def d_eclipse(m):
    m.poe(3079, 0, 0, 4.2, afunda=.1, cor=(1, .7, 1.5), raio=280); m.clarao(0, 0, (.5, .2, .9), 800)
    m.espalha([6080, 6162, 5963], 24, (-700, -60), (.7, 1.2), cor=(.8, .6, 1.2), raio=38)
    m.espalha([1101, 1102, 1160, 1109, 1222], 60, (-500, -20), (.8, 2.6), cor=(.9, .7, 1.3), raio=36, brilho=((.3, .1, .5), 220))
    m.espalha([5229, 5295, 5425, 5429, 5396], 34, (-600, -30), (.8, 1.4), cor=(.5, .38, .7), raio=24)
    m.espalha([994, 1008, 1010, 1056, 1082, 1086], 30, (-300, 0), (.6, 1.3), cor=(.7, .55, 1.1), raio=90)
    for k in range(26):         # pedacos do chao que ficaram no ar
        a, r = k * 2.4, 2300 + (k * 397) % 3300
        m.poe([1169, 1213, 1114, 1259, 1227][k % 5], r * np.cos(a), r * np.sin(a), .8 + (k % 4) * .5, y=60 + (k * 211) % 800, cor=(.62, .42, .95))


tema('o_forever-fall-03', semente=66, nome='Eclipse',
     forma=[('c', 0, 0, 1350), ('c', -2900, 1900, 1050), ('c', 2900, 1500, 1150), ('c', 1700, -2700, 1150), ('c', -2200, -2000, 950), ('c', 200, 3300, 820)],
     pontes=[([(-2900, 1900), (0, 0)], 150), ([(2900, 1500), (0, 0)], 150), ([(1700, -2700), (0, 0)], 150), ([(-2200, -2000), (0, 0)], 150), ([(200, 3300), (0, 0)], 140), ([(-2200, -2000), (1700, -2700)], 120), ([(2900, 1500), (200, 3300)], 120)],
     caminhos=[[(-2900, 1900), (0, 0), (2900, 1500)], [(1700, -2700), (0, 0), (-2200, -2000)], [(200, 3300), (0, 0)]], portais=[(-3250, 2250), (3300, 1750), (1900, -3150)], inicio=(-2650, 1650),
     torto=420, ondas=80, montanha=0, corte=1, nivel=-1500, fundo=900, beira=330, no_liquido=1, ate=420, morros=[(0, 0, 1200, 130), (1700, -2700, 1000, 200), (-2200, -2000, 900, -160)],
     tex=dict(base='vazio', caminho='runas', mancha='vazio2', pedra='pedra_x', liquido=None),
     luz=dict(amb=(.5, .4, .66), dif=(.46, .36, .6), dir=(.4, .7, -.5)), decora=d_eclipse)


# 7. Floresta dos Espiritos: noite sem fim. Corredores entre arvores mortas e agua que acende.
def d_espiritos(m):
    m.poe(6946, 0, 60, .8, cor=(.45, .8, 1.05), raio=140); m.clarao(0, 60, (.1, .5, .7), 600)
    m.espalha([7182, 7463], 13, (-260, 200), (.9, 1.5), cor=(.5, .75, .95), raio=52)
    m.espalha([4824, 4868], 24, (-60, 420), (.6, 1.0), cor=(.32, .5, .62), raio=110)
    m.espalha([6799, 6860, 6877, 6886, 6892, 7030], 70, (-200, 420), (.8, 1.4), cor=(.35, .55, .75), raio=26)
    m.espalha([6850], 7, (-700, -120), (.6, .9), cor=(.6, 1.0, 1.25), raio=60, brilho=((.05, .4, .55), 420))
    m.espalha([1199, 3943], 40, (-400, -20), (1.0, 2.6), cor=(.8, 1.2, 1.4), junto=1, folga=16, brilho=((.03, .22, .3), 170))
    m.espalha([7612, 7766], 6, (-420, -120), (.7, .9), cor=(.8, .95, 1.15), raio=60)
    m.espalha([5297, 5186, 4935, 5224], 22, (-300, 60), (.5, .9), cor=(.4, .55, .7), raio=100)


tema('o_forever-fall-04', semente=77, nome='Noite dos Espiritos',
     forma=[('s', [(-3600, 0), (-2400, 1900), (0, 2300), (0, 0), (0, -2300), (2400, -1900), (3600, 0)], 420), ('s', [(-3600, 0), (-2300, -1700), (0, -2300)], 420), ('s', [(3600, 0), (2300, 1700), (0, 2300)], 420),
            ('s', [(-3600, 0), (3600, 0)], 380), ('c', 0, 0, 900), ('c', -3700, 0, 720), ('c', 3700, 0, 850), ('c', 0, 2400, 700), ('c', 0, -2400, 700)],
     buracos=[('c', -1900, 60, 150), ('c', 1900, -60, 150)],
     caminhos=[[(-3700, 0), (-2400, 1900), (0, 2300), (2300, 1700), (3700, 0)], [(-3700, 0), (-2300, -1700), (0, -2300), (2400, -1900), (3700, 0)], [(-3700, 0), (3700, 0)], [(0, 2300), (0, -2300)]],
     portais=[(-4100, 60), (4200, -60)], inicio=(-3500, 0), torto=700, ondas=120, montanha=420, corte=.35, nivel=-120, fundo=160,
     tex=dict(base='noite', caminho='noite2', mancha='noite_b', pedra='pedra_n', liquido='l_noite'), liquido=dict(cor=(1.2, 1.2, 1.2), corre=15, transp=.1),
     luz=dict(amb=(.36, .46, .6), dif=(.3, .4, .52), dir=(-.4, .8, -.2), brilho=(.05, .5, .62), alcance=260), decora=d_espiritos)
# ---------------------------------------------------------------------------------------------- 164 a 183
# 8. Refugio dos Ancioes: a Cidade Afundada. Ruas de pedra no fundo do mar, coral e navios partidos.
def d_afundada(m):
    m.poe(758, 0, 0, 1.1, raio=420); m.clarao(0, 0, (.5, .15, .5), 800)
    m.poe(6547, -2500, 1700, .9, giro=.6, afunda=.12, cor=(.4, .7, .8), raio=260); m.poe(5987, 2600, 1500, .9, giro=2.2, afunda=.15, cor=(.4, .7, .8), raio=230)
    m.poe(6590 if 6590 in m.pecas else 6547, 2300, -1900, .7, giro=4, afunda=.2, cor=(.35, .6, .7), raio=220)
    for k in range(8):
        a = k * np.pi / 4; m.poe(684, 1050 * np.cos(a), 1050 * np.sin(a), .9, giro=-a, raio=70, cor=(1.3, 1.5, 1.5))
    m.espalha([698], 16, (-800, -100), (1.2, 2.2), cor=(1.2, 1.4, 1.4), raio=80, brilho=((.03, .3, .4), 300))
    m.espalha([648, 649, 651, 747, 801, 804, 856], 46, (-240, 300), (.8, 1.8), cor=(1.1, 1.3, 1.3), raio=120)
    m.espalha([731, 810, 863], 14, (-500, -20), (.5, .9), raio=150, brilho=((.15, .1, .45), 300))
    m.espalha([521, 528, 541, 542, 556, 609], 40, (-900, -60), (1.1, 1.9), cor=(.45, .85, .95), raio=34)
    m.espalha([650, 739, 735], 60, (-600, -10), (.8, 1.6), cor=(.6, 1.2, 1.2), junto=1, folga=10)


tema('o_ruin-4', semente=88, nome='Cidade Afundada',
     forma=[('c', 0, 0, 1700), ('s', [(-3400, 0), (3400, 0)], 620), ('s', [(0, -3200), (0, 3200)], 620), ('c', -2500, 1700, 900), ('c', 2500, 1500, 900), ('c', 2300, -1900, 900), ('c', -2400, -1700, 800), ('c', -3500, 0, 800), ('c', 3500, 0, 800),
            ('s', [(-2500, 1700), (0, 900), (2500, 1500)], 420), ('s', [(-2400, -1700), (0, -900), (2300, -1900)], 420)],
     caminhos=[[(-3500, 0), (3500, 0)], [(0, -3200), (0, 3200)], [(-2500, 1700), (0, 900), (2500, 1500)], [(-2400, -1700), (0, -900), (2300, -1900)]],
     portais=[(-3950, 0), (3950, 0), (0, -3550)], inicio=(-3200, 60), torto=260, ondas=70, montanha=1100, corte=0, nivel=-600,
     tex=dict(base='areia_m', caminho='mar_l', mancha='mar', pedra='pedra_m', liquido=None),
     luz=dict(amb=(.38, .56, .64), dif=(.34, .52, .56), dir=(.2, .95, .1)), decora=d_afundada)


# 9. Castelo dos Perdidos: o Castelo da Peste. Fortaleza no meio de um fosso podre, com cruzes e gaiolas em volta.
def d_peste(m):
    m.poe(7289, 0, 60, .8, giro=.0, cor=(.62, .6, .5), raio=560)
    for k, (x, z) in enumerate([(-1050, -1050), (1050, -1050), (-1050, 1050), (1050, 1050)]): m.poe(3746, x, z, 1.9, giro=k * 1.57, cor=(.8, .78, .66), raio=125)
    for k in range(4):
        a = k * np.pi / 2 + .785
    m.espalha([7317, 7344], 6, (-900, -300), (.7, .9), cor=(.75, .72, .62), raio=200)
    m.espalha([4849, 4858, 4889, 4930, 5047, 5180], 46, (-420, 220), (.7, 1.2), cor=(.52, .5, .4), raio=32)
    m.espalha([3968, 3948, 2943], 70, (-700, -30), (.7, 1.2), cor=(.75, .72, .6), junto=1, folga=24)
    m.espalha([2342, 2298, 2332, 2293, 2310], 40, (-700, -40), (.8, 1.3), cor=(.95, .9, .75), junto=1)
    m.espalha([2399, 4148], 18, (-600, -60), (1.0, 1.4), cor=(1.1, 1.1, .8), brilho=((.35, .5, .08), 280))
    m.espalha([363, 367, 368, 388, 535], 40, (-800, -30), (.9, 1.6), cor=(.6, .6, .48))
    m.espalha([3738, 3778], 5, (-700, -200), (.7, 1.0), cor=(.8, .75, .65), raio=110)


tema('o_ruin-3', semente=99, nome='Castelo da Peste',
     forma=[('c', 0, 0, 3300), ('c', -3300, -900, 900), ('c', 3300, 900, 900)],
     buracos=[('c', 0, 0, 1750)], pontes=[([(-2100, 0), (-1200, 0)], 170), ([(2100, 0), (1200, 0)], 170), ([(0, 2100), (0, 1200)], 170), ([(0, -2100), (0, -1200)], 170)],
     ilha=1450,
     caminhos=[[(-3500, -950), (-2300, -500), (-1400, 0), (0, -900), (1400, 0), (2300, 500), (3500, 950)], [(0, 2700), (0, 900)], [(0, -2700), (0, -900)], [(-2300, -500), (-1600, 1800), (0, 2600), (1800, 1700), (2300, 500), (1600, -1800), (0, -2600), (-1700, -1700), (-2300, -500)]],
     portais=[(-3850, -1050), (3850, 1050)], inicio=(-3250, -850), torto=200, ondas=80, montanha=760, corte=.4, nivel=-105, fundo=150, beira=140,
     tex=dict(base='peste', caminho='peste_l', mancha='peste_m', pedra='pedra_p', liquido='l_lodo'), liquido=dict(cor=(1, 1, 1), corre=15, transp=.1),
     luz=dict(amb=(.5, .5, .42), dif=(.5, .48, .34), dir=(.55, .6, .3), brilho=(.16, .2, .03), alcance=160), decora=d_peste)


# 10. Vila Ruinen: a Cidade em Guerra. Casas queimadas, catapultas e tempestade.
def d_guerra(m):
    casas = [7206, 7210, 7265, 7395, 7393, 7203, 7391]
    m.poe(7352, 0, 0, 1.3, cor=(.55, .48, .48), raio=170)
    for k, (x, z) in enumerate([(-1000, 850), (1000, 850), (-1000, -850), (1000, -850), (-1900, 850), (1900, 850), (-1900, -850), (1900, -850), (850, 1700), (-850, 1700), (850, -1700), (-850, -1700), (2750, 850), (-2750, -850), (850, 2600), (-850, -2600)]):
        m.poe(casas[k % 7], x + (k * 37) % 120, z + (k * 71) % 120, 1.05, giro=(k % 4) * 1.57 + .1, cor=(.42, .36, .36), raio=250)
        if k % 2: m.clarao(x - 260 * np.sign(x), z - 260 * np.sign(z), (.9, .38, .08), 360)
    m.espalha([3723, 3750, 3760, 3726, 3771], 22, (-900, -60), (1.3, 2.0), cor=(.8, .72, .7), raio=80)
    m.espalha([2306, 2347, 2312], 5, (-700, -200), (.6, .8), cor=(.9, .85, .85), raio=170)
    m.espalha([3749, 3758, 2342, 2443], 46, (-800, -30), (1.0, 1.7), cor=(.85, .75, .75), junto=1)
    m.espalha([1055], 34, (-900, -60), (1.0, 2.2), junto=1, brilho=((.8, .34, .07), 240))
    m.espalha([6318, 6323, 6331], 26, (-300, 260), (.7, 1.2), cor=(.35, .31, .32), raio=30)
    m.espalha([368, 388, 367, 363], 50, (-900, -30), (.9, 1.7), cor=(.6, .56, .6))


tema('o_ruin-2', semente=110, nome='Cidade em Guerra',
     forma=[('s', [(-3700, 0), (3700, 0)], 1300), ('s', [(0, -3300), (0, 3300)], 1300), ('c', 0, 0, 2300), ('c', -3700, 0, 1000), ('c', 3700, 0, 1000)],
     buracos=[('c', -2500, 1500, 160), ('c', 2300, -1700, 180)],
     caminhos=[[(-3900, 0), (3900, 0)], [(0, -3300), (0, 3300)], [(-1500, -2200), (-1500, 2200)], [(1500, -2200), (1500, 2200)]], larg=130,
     portais=[(-4300, 0), (4300, 0), (0, 3900)], inicio=(-3750, 80), torto=160, ondas=50, montanha=700, corte=.3, nivel=-200, fundo=200,
     tex=dict(base='guerra', caminho='guerra_l', mancha='guerra_b', pedra='pedra_gu', liquido='l_lodo'), liquido=dict(cor=(.6, .55, .6), corre=15),
     luz=dict(amb=(.44, .43, .5), dif=(.36, .36, .46), dir=(-.3, .8, .5)), decora=d_guerra)


# 11. Terra Amaldicoada: o Cemiterio dos Dragoes. Uma bacia branca com ossadas do tamanho de casas.
def d_dragoes(m):
    osso = (1.15, 1.1, 1.0)
    m.poe(1782, 0, 300, 3.6, giro=.2, afunda=.05, cor=osso, raio=300); m.poe(1770, 100, -900, 2.4, giro=1.7, afunda=.12, cor=osso, raio=300)
    m.poe(1724, -100, 1600, 3.6, giro=3.3, afunda=.1, cor=osso, raio=380); m.clarao(-100, 1600, (.15, .55, .2), 700)
    m.poe(1809, -2400, -1200, 1.8, giro=.8, afunda=.1, cor=osso, raio=330); m.poe(1824, 2500, -900, 1.8, giro=2.4, afunda=.1, cor=osso, raio=300)
    m.poe(1830, 2300, 1900, 3.0, giro=.4, afunda=.12, cor=osso, raio=300); m.poe(6986, -2500, 1700, 1.2, giro=2, afunda=.1, cor=(1.3, 1.25, 1.1), raio=260)
    for k in range(14):         # costelas em volta da bacia
        a = k * 2 * np.pi / 14; m.poe(1766 if k % 2 else 1764, 3150 * np.cos(a), 3150 * np.sin(a), 2.8, giro=-a + 1.57, afunda=.12, cor=osso, raio=120)
    m.espalha([1782, 1819, 1825, 1855], 16, (-1500, -100), (.8, 1.6), afunda=.1, cor=osso, raio=110)
    m.espalha([1689, 1792, 1712, 1878, 1859], 46, (-2500, -30), (.8, 1.8), cor=osso, junto=1)
    m.espalha([1796, 1802, 1737, 1806, 1919, 1932], 40, (-200, 420), (.8, 1.7), cor=(.95, .9, .8), raio=110)
    m.espalha([1914, 1918, 1927, 1935, 1940], 26, (-900, -30), (.8, 1.3), cor=(.75, .72, .62), raio=50)


tema('o_ruin-1', semente=121, nome='Cemiterio dos Dragoes',
     forma=[('c', 0, 0, 3700), ('s', [(-3500, 1500), (-5000, 2300)], 560), ('c', -5000, 2300, 720), ('s', [(3500, -1500), (5000, -2300)], 560), ('c', 5000, -2300, 720)],
     buracos=[('c', -1300, -2300, 330), ('c', 1500, -2500, 260), ('c', 1200, 500, 260)],
     caminhos=[[(-5000, 2300), (-3500, 1500), (-1200, 700), (0, -300), (1700, -300), (3500, -1500), (5000, -2300)], [(0, -300), (700, 2700)]],
     portais=[(-5400, 2500), (5400, -2500)], inicio=(-4650, 2100), torto=500, ondas=190, montanha=900, corte=.25, nivel=-230, fundo=200, morros=[(0, 0, 3300, -110)],
     tex=dict(base='osso', caminho='osso2', mancha='osso_v', pedra='pedra_o', liquido='l_veneno'), liquido=dict(cor=(.7, .9, .7), corre=15),
     luz=dict(amb=(.54, .55, .5), dif=(.52, .5, .42), dir=(.7, .5, -.2), brilho=(.12, .5, .16), alcance=260), decora=d_dragoes)
# ---------------------------------------------------------------------------------------------- 182 a 200
# 12. Terra Esquecida: o Deserto de Sangue. O maior de todos: dunas vermelhas e torres negras.
def d_sangue(m):
    torre = (.6, .42, .42)
    m.poe(2693, 0, -300, 1.7, cor=torre, raio=520); m.clarao(0, -300, (.7, .1, .06), 900)
    for i, x, z, e in ((2676, -3000, 1500, 1.7), (2667, 2900, 1800, 1.8), (2707, 2400, -2800, 1.6), (2676, -2300, -2900, 1.6), (2692, 300, 3300, 1.2)): m.poe(i, x, z, e, cor=torre, raio=e * .42 * m.pecas[i]['size'][0])
    m.espalha([279, 280, 283, 285, 287], 40, (-600, 420), (.9, 2.2), cor=(.75, .42, .38), raio=150)
    m.espalha([994, 1056, 1082, 1086, 1079], 46, (-3500, -60), (.6, 1.5), cor=(.6, .45, .48), raio=100)
    m.espalha([4559, 4560], 26, (-3500, -100), (.7, 1.6), cor=(.6, .3, .3), raio=70, brilho=((.5, .05, .04), 260))
    m.espalha([1724, 1739, 1819, 1878, 1792], 30, (-3500, -60), (.9, 2.0), afunda=.12, cor=(1.05, .9, .8), raio=60)
    m.espalha([523, 524, 527, 592, 598, 386], 40, (-3500, -60), (1.0, 2.0), cor=(.6, .4, .38), raio=50)


tema('o_de-1', semente=132, nome='Deserto de Sangue',
     forma=[('c', 0, 0, 4600), ('c', -4300, 1300, 1300), ('c', 4300, -1000, 1300)], buracos=[('c', 1500, 700, 330), ('c', -1500, -1100, 300), ('c', -1300, 2900, 280)],
     caminhos=[[(-5100, 1500), (-3000, 700), (0, 500), (2700, -900), (5100, -1200)], [(0, 500), (300, 2700)], [(2700, -900), (2400, -2300)], [(-3000, 700), (-2300, -2300)]],
     portais=[(-5450, 1600), (5450, -1300)], inicio=(-4800, 1400), torto=900, ondas=330, miudo=40, montanha=820, corte=.3, nivel=-330, fundo=200, mancha=.58,
     tex=dict(base='duna', caminho='duna2', mancha='obsid', pedra='pedra_d', liquido='l_sangue'), liquido=dict(cor=(1, 1, 1), corre=15),
     luz=dict(amb=(.56, .44, .42), dif=(.72, .56, .48), dir=(.75, .42, .3), brilho=(.4, .03, .03), alcance=220), decora=d_sangue)


# 13. Oasis: a agua virou cristal. Um anel em volta de um lago que brilha, com cristais do tamanho de torres.
def d_cristal(m):
    for k in range(9):
        a = k * 2 * np.pi / 9 + .3; r = 1120 + (k % 3) * 170
        m.poe([1564, 1597, 1638, 1473][k % 4], r * np.cos(a), r * np.sin(a), 2.6 + (k % 3) * .7, afunda=.1, y=float(m.nivel) - 20, cor=((1.2, .55, 1.4) if k % 2 else (.7, 1.0, 1.4)))
    m.poe(3079, 0, 0, 5.5, y=float(m.nivel) - 60, cor=(1.3, .8, 1.5)); m.clarao(1500, 0, (.4, .15, .6), 500)
    m.espalha([1094, 1119, 1105, 1260, 1229, 1283], 16, (-60, 500), (.9, 1.6), cor=(.95, .85, 1.2), raio=300)
    m.espalha([3435, 3441, 3189, 3169], 44, (-900, -20), (.7, 2.0), cor=(1.2, .8, 1.35), raio=70, brilho=((.28, .1, .42), 260))
    m.espalha([1101, 1102, 1160, 1151, 1109], 90, (-1100, -10), (.8, 2.4), junto=1, folga=16)
    m.espalha([3163, 3160, 3119, 3190, 3178, 3114], 18, (-300, 300), (.9, 1.6), cor=(.9, .85, 1.15), raio=170)
    m.espalha([1191, 1199], 40, (-900, -30), (1.6, 4.0), cor=(1, .9, 1.3), junto=1)
    m.espalha([5229, 5425, 5429], 18, (-700, -60), (.8, 1.2), cor=(.85, .7, 1.05), raio=24)


tema('o_de-2', semente=143, nome='Oasis de Cristal',
     forma=[('c', 0, 0, 2900), ('s', [(-2300, 900), (-3900, 1700)], 600), ('c', -4000, 1750, 850), ('s', [(2300, -900), (3900, -1700)], 600), ('c', 4000, -1750, 950), ('c', 700, 3000, 900)],
     buracos=[('c', 0, 0, 1500)], caminhos=[[(-4000, 1750), (-2300, 900), (-1500, 1700), (0, 2250), (1700, 1600), (2300, 0), (2300, -900), (4000, -1750)], [(-2300, 900), (-2200, -700), (-900, -2100), (900, -2100), (2300, -900)], [(0, 2250), (700, 3000)]],
     portais=[(-4400, 1950), (4450, -1950)], inicio=(-3700, 1600), torto=360, ondas=110, montanha=900, corte=.3, nivel=-130, fundo=260, beira=260,
     tex=dict(base='cristal', caminho='cristal_a', mancha='cristal_r', pedra='pedra_cr', liquido='l_cristal'), liquido=dict(cor=(1.2, 1.1, 1.3), corre=15, transp=.25),
     luz=dict(amb=(.54, .5, .62), dif=(.48, .44, .5), dir=(-.3, .8, .4), brilho=(.35, .14, .55), alcance=330), decora=d_cristal)


# 14. Campo de Batalha: o Mar de Lava. Placas de basalto entre vulcoes acesos.
def d_lava(m):
    for i, x, z, e in ((1011, -300, -3900, 1.2), (1015, -4300, -900, 1.2), (1081, 4400, 1500, 1.25), (1006, 900, 3800, 1.3), (1043, 1000, 100, 1.2), (993, -1500, 900, 1.0)): m.poe(i, x, z, e, y=float(m.nivel) - 60 if abs(x) + abs(z) > 3000 else None, cor=(1.15, 1, 1), raio=250 if abs(x) + abs(z) < 3000 else None)
    m.espalha([1002, 1005, 1012, 1029, 1049, 1051, 1063, 1068, 1076], 50, (-420, -10), (.5, 1.2), raio=90, brilho=((.7, .2, .04), 240))
    m.espalha([994, 1056, 1065, 1082, 1086, 1091], 40, (-600, 10), (.6, 1.4), raio=100)
    m.espalha([1027], 4, (-600, -150), (.8, 1.1), raio=90)
    m.espalha([996, 998, 1072, 997, 1089], 40, (-700, -20), (.5, 1.0), raio=70)
    m.espalha([1075, 1062], 14, (-500, -30), (.8, 1.4), raio=26)
    m.espalha([1033, 933], 10, (-600, -80), (.8, 1.2), cor=(.9, .7, .65), raio=80)


tema('o_de-3', semente=154, nome='Mar de Lava',
     forma=[('c', -3200, 2200, 1200), ('c', -1500, 900, 1300), ('c', 1000, 100, 1500), ('c', 3200, -1700, 1250), ('c', -900, -1900, 1150), ('c', 2600, 2200, 1100), ('c', -3300, -700, 900), ('c', 500, 2900, 750)],
     pontes=[([(-3200, 2200), (-1500, 900)], 260), ([(-1500, 900), (1000, 100)], 260), ([(1000, 100), (3200, -1700)], 260), ([(1000, 100), (-900, -1900)], 230), ([(1000, 100), (2600, 2200)], 230), ([(-1500, 900), (-3300, -700)], 200), ([(2600, 2200), (500, 2900)], 200), ([(-900, -1900), (-3300, -700)], 190), ([(500, 2900), (-1500, 900)], 190)],
     caminhos=[[(-3200, 2200), (-1500, 1200), (1000, 400), (3200, -1700)], [(1000, 400), (-900, -1900), (-3300, -700)], [(1000, 400), (2600, 2200), (500, 2900)]],
     portais=[(-3650, 2550), (3700, -2050)], inicio=(-2950, 1950), torto=500, ondas=110, montanha=0, corte=1, nivel=-110, fundo=140, beira=170, morros=[(3200, -1700, 1000, 180), (-900, -1900, 1000, 120)],
     tex=dict(base='basalto', caminho='cinza_q', mancha='basalto_b', pedra='pedra_l', liquido='l_lava'), liquido=dict(cor=(1.3, 1.2, 1.1), corre=15),
     luz=dict(amb=(.5, .4, .38), dif=(.5, .36, .3), dir=(.3, .8, .4), brilho=(1.2, .42, .08), alcance=300), decora=d_lava)


# 15. Terra Proibida: o Portao do Abismo. Uma subida estreita sobre o nada, ate a arena dos demonios.
def d_abismo(m):
    est = (.75, .55, .6)
    m.poe(4462, 0, -4550, 3.2, giro=0, cor=est, raio=560); m.clarao(0, -4000, (.9, .08, .06), 1000)
    for l in (-1, 1):
        m.poe(4380, l * 1050, -3900, 2.0, giro=l * 1.2, cor=est, raio=300); m.poe(2347, l * 1000, -2900, 1.1, cor=(.8, .6, .62), raio=200)
        for z in (3900, 2700, 1500, 300, -900): m.poe(4560 if z % 600 else 4559, l * 430 + m.torto_z(z), z, 1.3, giro=l * 1.57, cor=(.55, .4, .45), raio=75); m.clarao(l * 430 + m.torto_z(z), z, (.55, .05, .05), 240)
    m.espalha([4520, 4529, 4533], 14, (-600, -60), (1.4, 2.2), cor=(.9, .7, .7), raio=110)
    m.espalha([2442, 2358], 7, (-500, -90), (1.0, 1.5), cor=(.8, .6, .62), raio=130)
    m.espalha([994, 1056, 1065, 1079, 1082, 1086], 44, (-260, 30), (.6, 1.5), cor=(.5, .4, .46), raio=100)
    m.espalha([1101, 1102], 22, (-400, -20), (1.2, 2.6), cor=(1.0, .16, .2), raio=40, brilho=((.4, .04, .05), 220))
    for k in range(22):
        a, r = k * 2.4, 2500 + (k * 397) % 2600
        m.poe([1169, 1213, 1114, 1259][k % 4], r * np.cos(a), r * np.sin(a), 1 + (k % 4) * .6, y=-200 + (k * 211) % 1300, cor=(.32, .22, .26))


tema('o_de-4', semente=165, nome='Portao do Abismo',
     forma=[('c', 0, 4300, 950), ('s', [(0, 4300), (300, 2700), (-200, 900), (0, -1200)], 420), ('c', 300, 2600, 850), ('c', -200, 700, 1000), ('c', 0, -3500, 1750), ('c', -2100, 900, 850), ('c', 2200, 2300, 850), ('c', 2300, -700, 800)],
     pontes=[([(0, -900), (0, -2400)], 230), ([(-2100, 900), (-200, 700)], 170), ([(2200, 2300), (300, 2600)], 170), ([(2300, -700), (-200, 700)], 160), ([(2300, -700), (1000, -2900)], 150)],
     caminhos=[[(0, 4300), (300, 2700), (-200, 900), (0, -1200), (0, -3500)], [(-2100, 900), (-200, 900)], [(2200, 2300), (300, 2600)], [(2300, -700), (-200, 700)]],
     portais=[(0, 4950)], inicio=(0, 4000), torto=260, ondas=70, montanha=0, corte=1, nivel=-1700, fundo=900, beira=300, no_liquido=1, ate=420, rampa=(0, 1, -3300, 4300, 620, 0),
     tex=dict(base='abismo', caminho='abismo_l', mancha='abismo_r', pedra='pedra_a', liquido=None),
     luz=dict(amb=(.46, .38, .42), dif=(.46, .34, .36), dir=(.2, .7, .6)), decora=d_abismo)
