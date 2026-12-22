# Curva dos monstros do nível 139 ao 200

Uma conta só para a Praia do Esquecimento (139 a 145), o Novo Jogo+ e as masmorras de Laxe. Está em `tools/curva/curva.py`,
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
- Os níveis 100 a 138 não mudaram.
