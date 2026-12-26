# Drop do equipamento (nível 1 ao 200)

Uma regra só para as fichas dos 553 monstros que vivem no jogo. O programa é `tools/drops/distribuir.py`: a regra fica nas
tabelas do começo dele, e ninguém escolhe peça à mão numa ficha.

## A regra

- **Manda o nível de quem caça no mapa**, não o número no nome do monstro (tabela `NIVEIS`; do 119 para cima vale o nível do monstro).
- **Cada monstro solta a peça da vez**, a mais forte que se veste nesse nível, de todas as famílias. Solta também a anterior, com
  60% da chance, e a próxima, com 40% (um terço do 150 para cima). O chefe do 125 para cima solta a anterior tanto quanto a da vez.
- **Peças de 2 a 4 degraus abaixo** saem para vender no NPC. Do 80 para cima essa sobra vai só até o nível 75.
- **Cada mapa puxa para um lado**: armas, armaduras e escudos, ou joias e orbes (tabela `VOCACAO`). O Atlas do site mostra.
- **Ouro, poções, sheltoms, forces e cristais ficam como estavam.** As exceções são os monstros que não soltavam nada
  (tabela `VAZIOS`) e poucas fichas tão cheias que não sobrava lugar: nessas o resto caiu cerca de 10% (25% em duas da Dungeon).
- **Joia própria de chefe** (tabela `DO_CHEFE`): os 11 anéis de chefe e a pulseira Yagditha não caíam de ninguém.
- Traje, item de tempo, Item Divino, Armadura Mágica e montaria nunca entram (tabela `FORA`).

## A chance

O objetivo do 100 para cima é o mercado: a peça é rara o bastante para valer uma venda na lojinha.

| Nível | Monstro comum: 1 peça a cada | Chefe de mapa, por morte |
|---|---|---|
| 1 a 9 | 14 mortes | 60% |
| 20 | 20 | 60% |
| 40 | 32 | 60% |
| 60 | 55 | 60% |
| 76 | 110 | 60% |
| 80 a 99 (5 conjuntos) | 170 a 200 | 35% |
| 100 a 109 | 150 mortes | 35% |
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

- "1 peça" é qualquer uma das cerca de 18 do conjunto, não uma escolhida. Entre duas linhas até o 100 a conta é gradual.
- Os cinco conjuntos que se vestem no nível 80 contam como 80, 84, 88, 92 e 96, um atrás do outro.
- Chefe que volta a cada hora do jogo (48 segundos), do 80 para cima: 30% dessa chance.
- Masmorras 145 a 200: comum 1,6 vez, chefe 4 vezes. O Eternal cai de Eragon em 9%.
- Os chefes do Novo Jogo+ voltam a cada 6 minutos. Por isso a chance deles é baixa.
- Freio: o NPC paga um quinto do preço da peça. `--tabela` mostra o ouro e a venda por monstro, antes e depois, em cada mapa.
- Bônus de drop (eventos, poções, pets) continuam valendo por cima.

## Como mexer

    python3 tools/drops/distribuir.py             # escreve as fichas e as somas de tools/*/arquivos*.txt
    python3 tools/drops/distribuir.py --tabela    # só mostra o que cai em cada mapa
    python3 tools/drops/distribuir.py --conferir  # confere somas, limites e se toda peça tem lugar para cair

Rode sempre por último, depois dos geradores de monstros (`novojogo`, `masmorras`, `fimdejogo`, `conjuntos`). Pode rodar de novo:
o resultado é o mesmo. Mapa novo precisa de uma linha em `VOCACAO` e, abaixo do 119, em `NIVEIS`. Se a faixa ou o tipo de um mapa
mudar, `--atlas arquivo` escreve as linhas da tabela `GEAR` do `atlas.js` do site.

Entra na VPS com `tools/drops/atualizar.sh`, que leva também o `MapDrops.txt` (`mapdrops.md`).

## O erro antigo

O jogo divide o peso da linha pelo número de itens com conta inteira. Numa linha de peso 15 com 20 itens, cada item ficava
com zero. Assim o Eternal não caía de nenhum monstro comum, nem dos chefes do Novo Jogo+. Agora os pesos somam 10 milhões e o
sorteio do servidor tem 30 bits. O texto `DROP-ESCALA-10M` dentro do server.exe diz aos atualizadores que ele sabe ler a
escala nova: com um programa antigo os itens raros não sairiam.
O jogo lê até 254 letras e 32 itens por linha, e 200 itens por monstro.
A soma escrita na ficha pode passar de 10 milhões: o jogo sorteia dentro da soma. O programa sempre fecha em 10 milhões.
Outro erro da mesma família: linha de ouro sem a palavra `돈` não vale. Seis chefes (Hell Plant, Slayer, Ancient Golem, Royal Mummy,
Dark Stalker, Omicronos) estavam assim e não soltavam nada.
