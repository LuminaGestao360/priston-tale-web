"""Onde ficam o cabelo e o rosto em cada picture das cabeças (medidas de 0 a 1, de cima para baixo).

CABELO: picture -> (partes que são cabelo, partes que não são, modo)
  modo 'tudo'   tudo o que está nas partes
  modo 'cor'    só o que não tem cor de pele (cabelo verde, azul, roxo, cinza)
  modo 'verm'   só o que é vermelho (cabelo ruivo colado na pele)
  um quarto item, se houver: partes que são cabelo em qualquer cor
ROSTO: picture -> (olhos [(x, y)], raio da íris (x, y), centro do rosto x, altura da boca y;
         negativa = boca coberta por máscara, a marca só aparece em volta dos olhos)
"""
TODA = [[(0, 0), (1, 0), (1, 1), (0, 1)]]


def r(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


CABELO = {}
for n in ('ablue agreen ah01 ah03 ah04 ah07 ah08 apupple ared ayellow yun_hair01 yun_hair02 yun_hair03 yun_hair04 '
          'yun_hair05 yun_hair07 yun_hair08 yun_hair09 mmhe02 mmhe03 tfhf03 tfhd03b tfhd03b-a').split():
    CABELO[n + '.tga'] = (TODA, [], 'tudo')
for n in 'tfhe01 tfhe02 tfhe03'.split():
    CABELO[n + '.tga'] = (TODA, [], 'cor')
CABELO['mfhb01-h.bmp'] = (TODA, [r(.8, .55, 1, .72)], 'tudo')
CABELO['mfhb02-h.bmp'] = (TODA, [r(.24, .74, .46, .86)], 'tudo')
CABELO['mfhb03-h.bmp'] = (TODA, [r(0, .05, .25, .14)], 'tudo')
CABELO['mfbc01h-02.tga'] = ([r(0, 0, .55, 1)], [], 'tudo')
CABELO['yun_hair06.tga'] = (TODA, [r(.1, .55, .24, 1), r(.27, .38, .37, 1), r(.76, .35, 1, .62)], 'tudo')
CABELO['yun_hair10.tga'] = (TODA, [r(0, 0, .2, .68)], 'tudo')
CABELO['mmhe01.tga'] = (TODA, [r(.4, .55, 1, 1), r(0, 0, .12, .08)], 'tudo')
CABELO['tfhf01.tga'] = (TODA, [r(.03, .72, .34, 1)], 'tudo')
CABELO['tfhf02.tga'] = (TODA, [r(.74, .2, 1, .4)], 'tudo')
for n in 'mmhd01c_tie mmhd03c_tie tttttt tfhd01c_green tfhd02c_blue tfhd02e-a tfhd02e-b tfhd02e-c tfhd03c_pul'.split():
    CABELO[n + '.tga'] = (TODA, [r(0, .545, 1, .635), r(0, .785, 1, .87)], 'tudo')
CABELO['tfhd01b.tga'] = (TODA, [r(0, .12, .06, .68), r(0, .86, .45, 1)], 'tudo')
for n in 'tfhd01b-a tfhd01b-b tfhd01c_03'.split():
    CABELO[n + '.tga'] = (TODA, [r(0, .12, .19, .78), r(0, .86, .42, 1)], 'tudo')
for n in 'tfhd02b tfhd02b-a'.split():
    CABELO[n + '.tga'] = (TODA, [], 'cor')
CABELO['mfhb01-f.bmp'] = ([[(.4, 0), (1, 0), (1, 1), (.5, 1), (.5, .9), (.6, .72), (.75, .5), (.7, .26)]], [], 'cor')
CABELO['mfhb02-f.bmp'] = ([[(0, 0), (1, 0), (1, 1), (.65, 1), (.8, .7), (.8, .3), (.6, .21), (0, .2)]], [], 'verm')
CABELO['mfhb03-f.bmp'] = ([[(.12, 0), (1, 0), (1, 1), (.6, 1), (.68, .6), (.7, .27), (.55, .2), (.12, .22)]], [], 'cor')
CABELO['new face.bmp'] = ([r(.74, .2, 1, 1)], [], 'cor')
CABELO['mfhc01-01.bmp'] = ([[(0, 0), (.47, 0), (.5, .15), (.585, .36), (.605, .72), (.6, 1), (0, 1)], [(.84, .74), (.97, .62), (1, .8), (.83, .83)]], [], 'tudo')
CABELO['mfhc01h-01a.bmp'] = ([[(0, 0), (.49, 0), (.53, .05), (.61, .06), (.585, .36), (.605, .72), (.6, 1), (0, 1)], [(.84, .74), (.97, .62), (1, .8), (.83, .83)]], [], 'tudo')
CABELO['mfhc02.bmp'] = (TODA, [r(0, 0, .4, .6), [(.66, 0), (.77, 0), (.89, .27), (.8, .25)]], 'cor')
CABELO['mfhc02-01.bmp'] = (TODA, [r(0, 0, .4, .6), [(.66, 0), (.77, 0), (.89, .27), (.8, .25)], r(.38, 0, .63, .125), [(.52, .4), (.54, .25), (.61, .12), (.69, .17), (.61, .25), (.6, .4)], [(.42, .39), (.63, .39), (.63, .68), (.5, .71), (.27, .69), (.35, .58)]], 'cor')
for n in 'mfhc03 mfhc03_02'.split():
    CABELO[n + '.bmp'] = ([[(.4, .24), (1, .24), (1, 1), (.28, 1), (.44, .75), (.46, .45), (.37, .33)]], [], 'cor')
CABELO['mmha01.bmp'] = ([[(.6, 0), (1, 0), (1, 1), (.66, .95), (.62, .7), (.5, .5), (.5, .4), (.6, .3)]], [], 'tudo')
CABELO['mmha02.bmp'] = ([[(.38, 0), (1, 0), (1, 1), (.42, 1), (.4, .6), (.38, .2)], r(0, .86, .17, 1), r(.07, 0, .18, .3)], [r(.88, .33, 1, .53)], 'cor')
CABELO['mmha03.bmp'] = ([[(0, 0), (1, 0), (1, 1), (.55, 1), (.45, .8), (.4, .6), (.41, .3), (.3, .25), (0, .22)]], [], 'verm', [r(.55, 0, 1, 1)])
for n in 'mmhd01 mmhd01c_face'.split():
    CABELO[n + '.tga'] = ([[(.3, .18), (.45, .13), (.6, 0), (1, 0), (1, 1), (.44, 1), (.41, .8), (.43, .45), (.37, .3)]], [r(.2, 0, .38, .15)], 'tudo')
for n in 'mmhd02 mmhd02c_face'.split():
    CABELO[n + '.tga'] = ([[(.37, 0), (1, 0), (1, 1), (.3, 1), (.42, .82), (.44, .5), (.35, .2)]], [r(.69, .85, .79, 1), r(.2, 0, .37, .15)], 'tudo')
for n in 'mmhd03 mmhd03c_face'.split():
    CABELO[n + '.tga'] = ([[(0, 0), (.9, 0), (.9, .17), (.84, .2), (.84, .4), (1, .42), (1, .62), (.86, .62), (.86, 1), (.5, 1), (.42, .85), (.42, .6), (.5, .42), (.42, .2), (0, .2)]], [], 'cor')
CABELO['tmha01.bmp'] = ([[(0, 0), (1, 0), (1, 1), (.66, 1), (.5, .82), (.53, .6), (.47, .4), (0, .45)]], [], 'cor')
CABELO['tmha02.tga'] = ([[(0, 0), (1, 0), (1, 1), (.57, 1), (.525, .78), (.56, .55), (.53, .435), (0, .44)]], [], 'tudo')
CABELO['tmha03.bmp'] = ([[(0, 0), (.55, 0), (.63, .19), (.67, 0), (1, 0), (1, 1), (.68, .95), (.66, .82), (.52, .82), (.54, .62), (.49, .43), (.35, .4), (.2, .455), (.1, .41), (0, .4)]], [], 'tudo')
CABELO['tmhb01.bmp'] = ([[(0, 0), (1, 0), (1, .45), (.85, .41), (.75, .47), (.66, .56), (.6, .42), (.45, .345), (.3, .35), (.23, .41), (.16, .36), (0, .35)], [(.68, .7), (.85, .55), (1, .5), (1, .9), (.66, .95)]], [], 'tudo')
CABELO['tmhb02.bmp'] = ([[(.11, 0), (.65, 0), (.7, .25), (.72, 0), (1, 0), (1, .95), (.75, .92), (.62, .8), (.64, .53), (.5, .51), (.42, .35), (.3, .3), (.11, .28)]], [], 'tudo')
CABELO['tmhb_dae.bmp'] = ([[(.17, .06), (.18, 0), (.65, 0), (.62, .07), (.4, .1), (.33, .2), (.17, .2)], [(.72, 0), (1, 0), (1, .95), (.75, .92), (.62, .8), (.68, .6), (.83, .5), (.85, .3), (.72, .15)]], [], 'tudo')
CABELO['tmhb03.bmp'] = ([[(.09, 0), (1, 0), (1, 1), (.5, 1), (.5, .6), (.49, .4), (.42, .2), (.09, .24)]], [], 'cor')
for n in 'tmhc02 tmhc02-a tmhc02-a-01 tmh-c02c_face'.split():
    CABELO[n + '.bmp'] = ([[(0, 0), (.47, 0), (.655, .26), (.65, 0), (1, 0), (1, .53), (.78, .53), (.64, .4), (.5, .74), (.54, .5), (.48, .47), (.42, .42), (.38, .26), (.13, .31), (0, .22)], r(.7, .62, 1, .93)], [], 'tudo')
for n in 'tmhc03 tmhc03-a tmhc03-test-01 tmh-c03c_face'.split():
    CABELO[n + '.bmp'] = ([[(0, 0), (1, 0), (1, 1), (.64, 1), (.62, .72), (.52, .85), (.55, .5), (.45, .42), (.4, .25), (.13, .32), (0, .22)]], [r(.8, 0, 1, .11)], 'cor')
for n in 'tmh_dae tmh_4th_dae'.split():
    CABELO[n + '.bmp'] = ([[(0, 0), (.24, 0), (.2, .2), (.13, .31), (0, .24)], [(.9, 0), (1, 0), (1, .5), (.92, .3)], r(.7, .62, 1, .93)], [], 'tudo')
for n in 'tmhc01-2 tmhc01-4 tmhc01-4-01'.split():
    CABELO[n + '.bmp'] = ([r(0, .44, .6, 1)], [], 'tudo')

ROSTO = {}
for n in ('mfhb01-f', 'mfhb02-f', 'mfhb03-f', 'new face'):
    ROSTO[n + '.bmp'] = ([(.435, .342)], (.045, .045), .163, .69)
ROSTO['mfhc01-01.bmp'] = ([(.762, .346)], (.036, .042), .65, .57)
ROSTO['mfhc01h-01a.bmp'] = ([(.762, .346)], (.036, .042), .65, .57)
for n in ('mfhc02', 'mfhc02-01'):
    ROSTO[n + '.bmp'] = ([(.19, .247)], (.04, .042), .085, .465)
for n in ('mfhc03', 'mfhc03_02'):
    ROSTO[n + '.bmp'] = ([(.2, .55)], (.04, .042), .075, .765)
for n in ('mmha01', 'mmha02', 'mmha03'):
    ROSTO[n + '.bmp'] = ([(.24, .379)], (.032, .034), .095, .664)
ROSTO['mmha_dae.bmp'] = ([(.152, .465)], (.03, .034), .03, .745)
for n in ('mmhd01', 'mmhd01c_face', 'mmhd02', 'mmhd02c_face', 'mmhd03', 'mmhd03c_face'):
    ROSTO[n + '.tga'] = ([(.185, .515)], (.027, .034), .078, .783)
ROSTO['mmhd_dae.bmp'] = ([(.177, .517)], (.027, .034), .075, .783)
for n in ('mmhe_face_01', 'mmhe_face_02', 'mmhe_face_03'):
    ROSTO[n + '.tga'] = ([(.247, .515), (.477, .515)], (.028, .034), .362, .78)
ROSTO['tfhd01a.bmp'] = ([(.245, .39), (.59, .385)], (.05, .055), .42, .72)
ROSTO['tfhd02a.bmp'] = ([(.18, .255), (.57, .255)], (.05, .055), .37, .605)
ROSTO['tfhd03a.bmp'] = ([(.24, .39), (.607, .385)], (.05, .055), .42, .72)
ROSTO['tfhe.tga'] = ([(.245, .42), (.605, .42)], (.05, .055), .42, .72)
ROSTO['tfhf.tga'] = ([(.614, .376)], (.045, .05), .36, .7)
ROSTO['tmha01.bmp'] = ([(.33, .606)], (.03, .03), .207, .8)
ROSTO['tmha02.tga'] = ([(.083, .606), (.33, .606)], (.03, .03), .205, .79)
ROSTO['tmha03.bmp'] = ([(.336, .61)], (.03, .03), .207, .8)
ROSTO['tmha_dae.bmp'] = ([(.333, .61)], (.03, .03), .207, .8)
ROSTO['tmhb01.bmp'] = ([(.06, .583), (.418, .583)], (.04, .042), .235, .818)
for n in ('tmhb02', 'tmhb_dae'):
    ROSTO[n + '.bmp'] = ([(.268, .568)], (.035, .04), .1, .793)
ROSTO['tmhb03.bmp'] = ([(.283, .485)], (.037, .04), .1, .717)
for n in 'tmhc02 tmhc02-a tmhc02-a-01 tmh-c02c_face tmhc03 tmhc03-a tmhc03-test-01 tmh-c03c_face tmh_dae tmh_4th_dae'.split():
    ROSTO[n + '.bmp'] = ([(.265, .557)], (.036, .036), .12, -.85)
for n in 'tmhc01-1 tmhc01-3 tmhc01-3-01 tmh-c01c_face'.split():
    ROSTO[n + '.bmp'] = ([(.405, .42)], (.05, .05), .13, -.85)
