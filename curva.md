# Curva dos monstros do nível 92 ao 200

Uma conta só para os monstros comuns e chefes dos mapas do 92 ao 145, o Novo Jogo+ e as masmorras de Laxe. Está em `tools/curva/curva.py`,
que troca força, vida, defesa, absorção, poções e EXP dos `Monster/*.inf` sem mexer nos drops. Os geradores
`tools/masmorras/gerar.py` e `tools/novojogo/gerar.py` usam a mesma conta.

    python3 tools/curva/curva.py            # escreve
    python3 tools/curva/curva.py --tabela   # só mostra

Depois de mudar, atualize as somas de `tools/conjuntos/arquivos.txt`, senão o atualizador da VPS recusa os arquivos.

## O que estava errado

Contas feitas com as fórmulas do jogo e o melhor conjunto de cada nível (arqueira, cavaleiro, lutador):

- Absorção de 95% e 3 poções que devolvem metade da vida: 280 a 1.000 golpes por monstro comum.
- Um golpe tirava 700 a 2.000 de um personagem com 1.200 a 2.300 de vida: morte em 1 a 4 golpes.
- Defesa tão alta que o acerto ficava no mínimo (50%) com qualquer equipamento.
- Os chefes das masmorras bebiam 18 poções (9 vidas a mais), o que não cabe na hora do Desafio.

## O alvo

| | Mapa de UP | Masmorra |
|---|---|---|
| Golpes de habilidade por monstro, conjunto do nível em +10 | 10 | 13 |
| Golpes por chefe, já com as poções dele | 100 | 180 |
| Golpes para morrer, sem aging | 4 a 10 | 3 a 7 |
| Golpes para morrer, em +18 | 12 a 32 | 8 a 21 |
| Abates por nível | 17 mil a 22 mil | 14 mil a 18 mil |

- A dificuldade fica igual do 140 ao 200 para quem troca de conjunto a cada 10 níveis. Quem não troca sente.
- Ritmo estimado sozinho, caçando grupos de 4: 15 a 21 horas por nível, perto de 1.100 horas do 140 ao 200. Grupo é mais rápido.
  É conta, não medida em jogo. O número a acertar primeiro é o `exp()` de `curva.py`.
- Os abates por nível caíram pela metade, então cada nível rende metade das peças que `drops.md` calculava. A chance por
  morte não mudou.
- `rsExpCap` (servidor) segura a EXP de uma morte em 2 bilhões. Sem isso, um chefe 200 no domingo de EXP com poção de 100%
  passava do limite do número e virava EXP negativa. O texto `EXP-TETO-2B` no server.exe diz aos atualizadores que ele tem isso.

## Do 117 ao 138

- 52 monstros comuns e 8 chefes de mapa, mais o Elder Tulla do Desafio 120, usam a mesma conta. EXP dos comuns: 2,5 vezes a antiga.
  Chefes ficam com a maior entre a EXP antiga e a da conta.
- Na Slab, três monstros (`117_IBomber`, `118_LGuardian`, `120_IElite`) tinham 3 de vida e defesa 17 a 20: morriam num golpe e
  davam 1,3 a 3,6 milhões de EXP. Agora são monstros normais.
- Fora da conta: Kelvezu, Mokova, Gorgon Titan, Ouroboros e as versões de castelo, evento e SOD.
- Os números antigos estão em `tools/curva/antes.txt`. Para devolver uma faixa: `python3 tools/curva/curva.py --voltar 117 138`,
  depois refaça as somas de `arquivos.txt`. Rodar `curva.py` sem opção põe a curva de novo.

## Do 92 ao 116

- Antes, do 95 ao 119 cada nível pedia de 30 a 90 mil abates, com 20 a 75 golpes por monstro. Era um muro no meio do jogo.
- 54 monstros comuns usam `meio(lv)`: 10 golpes por monstro com o conjunto do nível em +10, vida de 5.700 (92) a 10.600 (116).
  A EXP mira 14 mil abates por nível (`ABATES`), lida da tabela `LevelTable.h`.
- A tabela de EXP pede 20% a mais por nível até o 119 e **cai** no 120. Por isso a EXP dos comuns até o 121 para em `EXP_TETO`
  (7,25 milhões): sem o teto, um monstro 119 daria mais que um 122. Do 115 ao 119 sobram de 17 a 34 mil abates por nível.
- Chefes desses mapas (Babel, Bonehound, Morgonia, BlueMountain, Redeye, Turtledragon) só mudam na EXP, nunca para menos.
- Fora da conta: Omicronos, Fury, Ratoo Lord, Valento, Mokova, Hest e Ratoo do nível 100 (mapas do 80), castelo e eventos.
- É conta, não medida em jogo. Para devolver: `python3 tools/curva/curva.py --voltar 92 116` e refaça as somas.
