# Taxa de drop do equipamento (nível 100 ao 200)

Uma regra só para os 293 monstros que soltam equipamento do nível 100 para cima. O objetivo é o mercado: a peça é rara o
bastante para valer uma venda na lojinha, e quanto maior o nível, mais rara.

| Conjunto | Monstro comum: 1 peça a cada | Chefe de mapa, por morte |
|---|---|---|
| 100 a 109 | 150 mortes | 50% |
| 110 a 116 | 400 | 30% |
| Abyss, Verus (117 a 120) | 1.000 | 15% |
| Vertex, Lunatic (125 a 130) | 1.500 | 12% |
| Amentia, Degney (135 a 137) | 2.000 | 10% |
| Titoum (140) | 2.500 | 8% |
| Ibuki e Anima juntos (144) | 3.500 | 7% |
| Solaris 150 | 4.500 | 6% |
| Rubrion 160 | 6.000 | 5% |
| Azuron 170 | 8.000 | 4% |
| Violeth 180 | 11.000 | 3% |
| Nocturne 190 | 16.000 | 2% |
| Eternal 200 | 26.000 | 1,2% |

- "1 peça" é qualquer uma das cerca de 18 do conjunto, não uma escolhida.
- Conjunto acima do nível do monstro: um terço. Conjunto mais de 12 níveis abaixo: metade.
- Masmorras 145 a 200: comum 1,6 vez, chefe 4 vezes. O Eternal cai de Eragon em 9%. (Em 24/12/2026 a chance dele triplicou, como pede a Bíblia do jogo.)
- Os chefes do Novo Jogo+ voltam a cada 6 minutos. Por isso a chance deles é baixa.
- Medida: um personagem mata uns 40 mil monstros por nível (EXP do nível dividida pela EXP do monstro).
- Monstro comum do nível 101 para cima: o equipamento abaixo do nível 100 soma no máximo 4% (era 6% a 21%). O NPC paga um
  quinto do preço, e essa venda enchia o jogo de ouro.
- Bônus de drop (eventos, poções, pets) continuam valendo por cima.

## Como mexer

Mude a tabela `TAXA` em `tools/drops/equilibrar.py` e rode:

    python3 tools/drops/equilibrar.py '[project]/dist/server/GameServer'

Rode sempre por último, depois dos geradores que escolhem o que cai de cada monstro (`fimdejogo`, `conjuntos`, `novojogo`,
`masmorras`). Depois refaça `tools/conjuntos/arquivos.txt` com `tools/conjuntos/manifesto.py`. Ele entra na VPS com
`tools/conjuntos/atualizar.sh`.

O corte do equipamento abaixo do nível 100 só é feito na primeira vez (a marca `//TAXAS-DE-DROP` diz que já foi feito).

## Equipamento 80 nos mapas do 80 ao 104

Os cinco conjuntos que se vestem no nível 80 (códigos 116 a 120) quase não caíam entre o 80 e o 104: eram horas sem trocar de
peça. `tools/drops/faixa80.py` põe um conjunto em cada mapa, do mais fraco ao mais forte:

| Mapa | Conjunto | 1 peça a cada |
| --- | --- | --- |
| Dun-6a | 116 | 150 monstros |
| iron-1 | 117 | 150 |
| iron-2 | 118 | 200 |
| ice1 | 119 | 300 |
| ice_2 | 120 | 450 |

Um monstro que vive em dois desses mapas fica com o conjunto do primeiro. O `SB_104_devilbird` fica de fora: já tem os 200 itens
que o jogo lê. As fichas do 100 para baixo somavam 10 mil, e o programa multiplica tudo por mil (marca `//PESOS-VEZES-MIL`) para
caber "1 em 450". A chance do que já caía muda menos de 1%.

    python3 tools/drops/faixa80.py '[project]/dist/server/GameServer'

As fichas mudadas entram em `tools/aventura/arquivos.txt` e em `tools/conjuntos/arquivos.txt`.

## O erro antigo

O jogo divide o peso da linha pelo número de itens com conta inteira. Numa linha de peso 15 com 20 itens, cada item ficava
com zero. Assim o Eternal não caía de nenhum monstro comum, nem dos chefes do Novo Jogo+. Agora os pesos somam 10 milhões e o
sorteio do servidor tem 30 bits. O texto `DROP-ESCALA-10M` dentro do server.exe diz aos atualizadores que ele sabe ler a
escala nova: com um programa antigo os itens raros não sairiam.
O jogo lê até 254 letras e 32 itens por linha, e 200 itens por monstro.
