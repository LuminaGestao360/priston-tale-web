"""Textos em portugues das telas de carregamento com historia.

Coordenadas na imagem original (1920x1280). Cada bloco:
  apaga  caixa (x0, y0, x1, y1) onde esta o texto em ingles; ou
  linhas de onde ate onde (x) vai cada linha em ingles, para nao tocar no desenho em volta
  x, y   ponto da primeira linha: centro (alinha "m") ou borda esquerda (alinha "l")
  brilho cor do halo atras das letras (padrao: quase preto)
  texto  uma linha por linha; vazia pula
"""

HISTORIAS = {
    "map-all-all": [dict(linhas=[(498, 1462), (434, 1528), (654, 1304), (620, 1342), (356, 1604), (454, 1508), (452, 1508), (602, 1360), (606, 1354), (506, 1454), (728, 1230), (606, 1354), (628, 1330), (706, 1256), (740, 1220), (766, 1194)], x=978, y=366, passo=34.2, brilho=(62, 24, 6), texto="""\
Séculos depois, o continente de Priston prosperou
e o povo da Terra de Priston passou a viver em paz e harmonia,
criando uma cultura só sua.
Mas foi preciso recomeçar do zero,
pois a herança de seus ancestrais havia se perdido.
Quase nada restou do passado,
além dos costumes mais simples da vida.
As duas nações mantinham boas relações,
mas não tão fortes quanto as de seus ancestrais.
Os povos de Wisen e Tyon fundaram as nações
chamadas Morion e Temskron.
O nome Morion veio de seu modo de vida,
que valorizava a moral e a religião,
e o nome Temskron veio
do nome de dois deuses,
Tempritos e Skronipe.""")],
    "map-all-mrin": [dict(apaga=(1180, 380, 1850, 770), x=1516, y=404, passo=34.2, texto="""\
Os Morions,

que vivem no norte
da Terra de Priston, adoram um deus
chamado Pritos e são muito religiosos.
Por causa da sua fé,
desenvolveram uma cultura espiritual.
Alguns Morions dominam
vários tipos de magia.
Cavaleiros e sacerdotisas são
muito fortes contra os mortos-vivos.""")],
    "map-all-tscr": [dict(linhas=[(424, 1572), (374, 1622), (410, 1586), (544, 1450), (584, 1412), (728, 1266)], x=996, y=838, passo=34.4, corpo=32, espaco=2, texto="""\
Os Temskrons acreditam ter sido criados por dois deuses,
Tempritos e Skronipe. Dizem que o nome da nação nasceu
do nome desses dois deuses. Eles vivem no sul
da Terra de Priston e são famosos como artesãos.
Os Temskrons têm uma força física extraordinária
e nasceram para o combate.""")],
    "map-ch-ac": [dict(apaga=(1040, 1018, 1810, 1162), x=1420, y=1038, passo=34.2, texto="""\
O sangue e o suor de inúmeros
guerreiros sem nome foram absorvidos
pela areia e se tornaram uma árvore
que protegerá o oásis no deserto.""")],
    "map-ch-at": [dict(linhas=[(54, 820), (54, 918), (54, 510), (54, 784), (54, 708), (54, 796)], x=62, y=955, passo=34.2, alinha="l", texto="""\
A bela floresta de bordos surgiu
diante deles a caminho do norte,
além das terras devastadas.
Então apareceram pessoas de trajes magníficos
e de grande poder mágico,
dizendo que ali era o território dos Morions.""")],
    "map-ch-ft": [dict(linhas=[(64, 494), (64, 754), (64, 652), (64, 602), (64, 762), (64, 484), (64, 608)], x=70, y=938, passo=34.2, alinha="l", texto="""\
Procurando seus companheiros
no deserto sem fim coberto de areia,
a entrada de um templo antigo
surgiu diante de seus olhos.
Na entrada havia um machado
que perdera seu mestre.
Chamaram o lugar de Templo Maldito.""")],
    "map-ch-knight": [dict(apaga=(950, 948, 1880, 1160), x=1411, y=968, passo=34.2, texto="""\
Os Devilians fugiram e se esconderam
na masmorra antiga depois de perder a guerra.
Queriam ocultar ali a sua existência.
Mas a realeza convocou a nação para destruir
os monstros da masmorra antiga.
A caçada aos monstros já começou.""")],
    "map-ch-meca": [dict(apaga=(100, 1034, 975, 1180), x=536, y=1055, passo=34.2, texto="""\
A Terra dos Goblins fica no extremo oeste
do continente, onde florescem as acácias.
Quem pisar na Terra dos Goblins
será punido.""")],
    "map-ch-mg": [
        dict(apaga=(1080, 815, 1290, 860), x=1087, y=836, passo=34.2, alinha="l", texto="Santuário"),
        dict(apaga=(1265, 850, 1500, 892), x=1290, y=870, passo=34.2, alinha="l", texto="das Trevas"),
        dict(linhas=[(1080, 1368), (1080, 1844), (1080, 1876), (1080, 1654), (1080, 1786), (1080, 1656), (1080, 1518), (1080, 1744)], x=1087, y=940, passo=34.2, alinha="l", texto="""\
Depois da derrota,
os que restaram se esconderam na caverna.
Muito tempo se passou enquanto esperavam
o chamado de seu mestre.
Seus sonhos se transformaram em ódio,
que contaminou outras criaturas
e as tornou monstros.
A condenação caiu sobre a caverna.""")],
    "map-ch-pk": [dict(linhas=[(72, 608), (72, 874), (72, 1040), (72, 664)], x=79, y=1075, passo=34.2, alinha="l", texto="""\
Devastada pela guerra antiga,
esta terra não vê nascer flores nem árvores.
Tudo é tristeza quando o crepúsculo cobre o solo estéril.
E então a noite cai sobre o deserto.""")],
    "map-ch-pt": [dict(apaga=(1210, 275, 1900, 488), x=1222, y=295, passo=34.2, alinha="l", texto="""\
Um dia,
ele seguiu um enxame de abelhas
e encontrou uma caverna.
Ela estava cheia de abelhas,
transformadas em monstros poderosos
por uma maldição desconhecida.""")],
    "map-SOD": [dict(apaga=(1020, 860, 1905, 1180), x=1460, y=882, passo=34.2, texto="""\
SOD (Sobreviva ou Morra)

O SOD é um jogo de sobrevivência
realizado em Navisko, no deserto.
A batalha acontece na praça fechada
no alto da escadaria
do anfiteatro.
Viva um combate feroz e sangrento
entre guerreiros e monstros.""")],
    "map-tw-nvsc": [dict(linhas=[(616, 1344), (638, 1322), (480, 1482), (570, 1392), (710, 1250), (694, 1266), (574, 1384)], x=980, y=690, passo=34.2, texto="""\
Navisko fica no meio do deserto.
Por causa da sua localização,
muitos guerreiros passam por aqui ao cruzar o deserto.
Mas os moradores de Navisko viram monstros
à noite por uma maldição desconhecida,
e a cidade foi fechada.
Hoje, só alguns lojistas vivem aqui.""")],
    "map-tw-pillai": [dict(linhas=[(650, 1304), (614, 1344), (606, 1352), (574, 1380), (468, 1490)], x=972, y=905, passo=34.2, texto="""\
Pillai representa o poder dos Morions.
A cidade inteira flutua no ar
graças ao poder da magia. É um lugar lindo,
onde se sente o perfume da natureza.
A cultura simples e serena dos Morions vai encantar você.""")],
    "map-tw-rica": [dict(linhas=[(698, 1214), (606, 1308), (640, 1272), (524, 1388), (572, 1342), (708, 1204)], x=955, y=740, passo=34.2, texto="""\
Capital dos Temskrons,
Ricarten vive cheia de guerreiros
que vêm negociar armas e itens.
Suas lojas atraem guerreiros de alto nível,
e aqui você tem toda a liberdade
para comprar e trocar itens.""")],
    "map-user_001": [
        dict(apaga=(1125, 870, 1810, 976), x=1140, y=891, passo=34.2, alinha="l", texto="""\
São precisos ao menos 6 guerreiros fortes
para controlar o poder dos
monstros invocados, chamados"""),
        dict(apaga=(1125, 1006, 1460, 1046), x=1140, y=1026, passo=34.2, alinha="l", inclina=True,
             texto="Santos Guardiões."),
        dict(apaga=(1125, 1076, 1850, 1184), x=1140, y=1096, passo=34.2, alinha="l", texto="""\
Armados com espadas enormes,
eles cumpriram a missão de Deus,
com um brilho sagrado em seus corpos.""")],
}
