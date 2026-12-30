
## WORLD BOSS: aviso para todos (2026-12-30)
Quando nasce um grande chefe, todos os que estao online recebem uma linha no chat ("WORLD BOSS> Nome surgiu em Mapa!") e a
pagina mostra um aviso (#PTDAILY|H|N|texto). Contam: os chefes de mapa que vem no maximo 6 vezes por dia, Babel, Valento e
os das Grandes Cacadas. Os de hora em hora ficam de fora para nao encher a tela (Chefes.cpp, WB_HOURS).

## Cristais: limite de 3
Cada personagem pode ter no maximo 3 monstros de cristal vivos ao mesmo tempo (OnSever.cpp, CRYSTAL_MAX). O quarto volta
para a mochila. Os soldados do Bless Castle continuam com o limite proprio.
Se o dono entra numa cidade, o monstro de cristal some (Cristal_LeftInTown). Pets e invocacoes de skill nao mudam.
