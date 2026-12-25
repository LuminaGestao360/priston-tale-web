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

- 53 monstros comuns (o Sylers, do 139, tinha ficado de fora e aguentava 57 vezes mais que os vizinhos) e 8 chefes de mapa, mais o Elder Tulla do Desafio 120, usam a mesma conta. EXP dos comuns: 2,5 vezes a antiga.
  Chefes ficam com a maior entre a EXP antiga e a da conta.
- Na Slab, três monstros (`117_IBomber`, `118_LGuardian`, `120_IElite`) tinham 3 de vida e defesa 17 a 20: morriam num golpe e
  davam 1,3 a 3,6 milhões de EXP. Agora são monstros normais.
- O Gorgon Titan e o Sprin Titan tinham na ficha o nome de monstros comuns, e as Torres Sem Fim 2, 3 e 4 punham os Titãs no lugar deles. Agora têm nome próprio. O ouro das quatro Torres caiu 30%.
- Fora da conta: Kelvezu, Mokova, Gorgon Titan, Ouroboros e as versões de castelo, evento e SOD.
- Os números antigos estão em `tools/curva/antes.txt`. Para devolver uma faixa: `python3 tools/curva/curva.py --voltar 117 138`,
  depois refaça as somas de `arquivos.txt`. Rodar `curva.py` sem opção põe a curva de novo.

## Do 80 ao 119

`tools/curva/faixa80.py` (números antigos dos monstros em `antes80.txt`, tabela antiga em `tabela-antes80.txt`).

O que estava errado: do 100 ao 116 cada monstro pedia de 50 a 100 golpes (de 117 em diante são 10), a EXP pedida saltava do 88 para
o 89 e o 119 pedia quase o triplo do 120. Pela conta desta página, eram perto de 2.000 horas do 100 ao 119.

- **Tabela** (`LevelTable.h`, `LevelTableSum` em `playsub.cpp`): do 89 ao 119 cada nível pede 17,6% a mais que o anterior, até 84
  bilhões no 119. Do 120 em diante cada nível pede o mesmo de antes. Fica no **jogo e no servidor**: os dois têm de ir ao ar juntos.
  Personagem já criado não perde nível; do 100 ao 169 pode ganhar alguns (até 8).
- **Monstros** (96, nos 17 mapas da lista `MAPAS`): vida, ataque e defesa só diminuem, e emendam com o 117. A EXP segue o nível do
  mapa, não o número no nome. Os que `curva.py` escreve não são tocados.
- Sete chefes e 11 monstros que também vivem em mapas de nível menor ficam em `curva.py` (`MEIO`, `MEIO_CHEFE`): 10 golpes por monstro, a
  mesma conta de abates, e o chefe dá até 5 vezes a EXP de um monstro do mapa. Os do 117 ao 121 dão no mínimo `EXP_TETO`.
- **Resultado estimado**, sozinho, sem bônus: 4 a 11 mil monstros por nível, 10 a 17 golpes, 4 a 11 horas por nível, perto de 140
  horas do 100 ao 119. É conta, não medida em jogo. Abaixo do 100 não há conta de golpes, só de monstros.
- A chance de drop não mudou, e os outros chefes também não.
- O texto `CURVA-80-119` no server.exe diz ao atualizador dos conjuntos que ele tem a tabela nova.

Para mudar o ritmo, o número é o `abates()`.
- A bênção das ajudantes (Pria, Stonia, Tairee) continua em +50%, +75% e +100% até o nível 100. Do 101 em diante a parte de EXP é
  +25% (`BeginnerBuffExpHigh` em `OnSever.cpp`); tempo, drop, vida e mana não mudaram.
- A EXP que não vem de monstro está em `aventura.md`.
