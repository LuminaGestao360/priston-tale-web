
## WORLD BOSS: aviso para todos (2026-12-30)
Quando nasce um grande chefe, todos os que estao online recebem uma linha no chat ("WORLD BOSS> Nome surgiu em Mapa!") e a
pagina mostra um aviso (#PTDAILY|H|N|texto). Contam: os chefes de mapa que vem no maximo 6 vezes por dia, Babel, Valento e
os das Grandes Cacadas. Os de hora em hora ficam de fora para nao encher a tela (Chefes.cpp, WB_HOURS).

## Cristais: limite de 3
Cada personagem pode ter no maximo 3 monstros de cristal vivos ao mesmo tempo (OnSever.cpp, CRYSTAL_MAX). O quarto volta
para a mochila. Os soldados do Bless Castle continuam com o limite proprio.
Se o dono entra numa cidade, o monstro de cristal some (Cristal_LeftInTown). Pets e invocacoes de skill nao mudam.

## Pontos de caca (2026-12-31)
Nos mapas de caca os monstros nascem so em volta de 10 pontos: 3 vermelhos (14 monstros), 3 laranja (9) e 4 amarelos (5);
nos primeiros mapas (ate o nivel 19) 10, 7 e 4. O teto do mapa e a soma dos pontos (no maximo 98), e o ritmo de nascimento e
o do .spm: o servidor nao fica mais pesado. Cidades, castelo, arenas e mapas pequenos ficam como eram. Nada e gravado no .spp.
Codigo: Chefes.cpp (Pontos_Cap), linhas #PTDAILY|H|C|x;z;tamanho, bolinhas em playsub.cpp (MapMarks 32 a 43, cacadas.js).
VPS: tools/pontos/atualizar.sh.
