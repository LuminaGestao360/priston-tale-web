# Asas

Cada personagem tem **uma asa, que evolui em oito formas** com o que ele conquista. A forma dá dano e vida na Força do Mundo (`forca.md`); a aparência é livre. A asa vestida dá também um **bônus leve** em pontos, e o **brilho** (5 níveis) vale para todas. O jogador evolui na aba **Evoluir asa** do Guarda-roupa e escolhe a aparência na aba **Asas**; quem está no mesmo mapa vê.

## A asa que evolui

| Forma | Asas (nº) | Nível | Plumas dos capítulos | Troféu do chefe | Engaste | Lembranças | Força |
|---|---|---|---|---|---|---|---|
| 1 | Folha (1) | 40 | 8 do 1 | Guilty Gorden | nenhum | 100 | 2% |
| 2 | Fada (11) | 60 | 10 do 2 | Bloody Rose | Simples | 300 | 3% |
| 3 | Andorinha (2) | 80 | 8 do 3 | Fury | Simples | 600 | 4% |
| 4 | Corvo (10) | 100 | 21 do 4 e 5 | Kelvezu | Forte | 1000 | 5% |
| 5 | Cristal (3) | 120 | 27 do 6 e 7 | Midranda | Forte | 2000 | 6% |
| 6 | Maré (13) | 145 | 18 do 8 | Samsara | Raro | 4000 | 8% |
| 7 | Fênix (14) | 170 | 42 do 9 e 10 | Hellbeast | Raro | 8000 | 10% |
| 8 | Dragão (12) | 200 | 54 do 11 e 12 | Eragon | Lendário | 12000 | 12% |

- **Plumas**: cada Selo da Jornada dá 1 (Bronze), mais 2 (Prata), mais 3 (Ouro). São contadas direto dos Selos, então quem já tinha Selos já tem as plumas. Outras caem nas caçadas dos mapas da Jornada (1 a cada 500 monstros, `pluma_cai`); só essas podem ser dadas a outro jogador do mesmo mapa.
- **Troféu**: do chefe que fecha o capítulo, garantido para todos que ajudaram a derrubar (os mesmos que recebem o chefe na Jornada). É do personagem.
- **Engaste**: encomendado com Lembranças (500, 1000, 2500, 5000) enquanto os Ofícios não existem.
- Evoluir nunca falha, e a forma nunca se perde. A asa evoluída é vestida na hora só se ele estava com a forma anterior (ou sem asa): quem escolheu outra aparência continua com ela. O brilho passa de forma em forma. Uma conta GM evolui de graça.
- **Quem já jogava** começa na forma do seu nível na primeira vez que entra (40 Folha, 80 Andorinha, 120 Cristal) e, se já tinha uma asa rara, ela continua contando na Força. As raras caçadas ou compradas depois disso são só aparência.
- Regras puras, sem o jogo: `SrcServer/AsaConta.h`, com o teste em `tools/asas/teste.cpp`. Números: `Asas.txt`. O resto: `SrcServer/Asas.cpp` (as linhas `#PTDAILY|EVO|` estão descritas no começo).
- Fica em `DataServer\Asas\NN\<personagem>.evo`: forma, asas raras de antes (bits) e troféus (bits); engastes; plumas da caçada de cada forma.
- Chat: `/asa_evoluir`, `/asa_engaste`, `/asa_dar_pluma F N NOME` e, para o GM testar, `/asa_forma N` (0 a 8).

## As aparências

| Nº | Asas | Quem pode usar |
|---|---|---|
| 1 | Asas de Folha | forma 1 |
| 2 | Asas de Andorinha | forma 3 |
| 3 | Asas de Cristal | forma 5 |
| 4 | Asas da Estrela | Estrela da Classe |
| 5 | Asas do Castelo | clã dono do Bless Castle |
| 6 | Asas de Brasa | clãs nº 1 a 3 do SOD |
| 7 | Asas da Masmorra | Top 3 do dia das Masmorras |
| 8 | Asas da Glória | campeão da classe no Torneio |
| 9 | Asas do Mestre | contas `*GM_ACCOUNT` (que podem usar todas) |
| 10 | Asas do Corvo | forma 4; só a aparência: chefes de nível 100+ |
| 11 | Asas de Fada | forma 2; só a aparência: chefes de nível 50+, ou 4900 gemas |
| 12 | Asas de Dragão | forma 8; só a aparência: chefes das masmorras 145 a 200, ou 6900 gemas |
| 13 | Asas da Maré | forma 6; só a aparência: qualquer monstro onde a Maré subiu |
| 14 | Asas de Fênix | forma 7; só a aparência: Grandes Caçadas de nível 100+, ou 8900 gemas |

## Bônus e brilho

- Bônus: tabela em `sinbaram/sinAsaBonus.h` (o site repete em `asas-historia.js`: mudar os dois). Vida, mana, defesa ou precisão valem 10 + metade do nível, e mais 20% por brilho. Absorção e regenerações ganham +1 no brilho 3 e +2 no 5. Não vale no Torneio (campo 83).
- Quem aplica é o jogo (`SetItemToChar`), com as asas e o brilho que o servidor informa.
- **Brilho** 1 a 5, um só para todas as asas (mais 1% de Força cada) e um para a aura. Paga-se em Lembranças ou em gemas (o resultado é o mesmo, a gema só poupa tempo), nunca falha e nunca se perde. Aura com brilho dá +2% de EXP por nível, dentro do teto do `Auras.txt`. O brilho da aura custa menos (`custo_aura`, `gemas_aura`), fica guardado quando ela acaba e volta na próxima que o personagem ganhar, seja qual for. GM fortalece de graça.
- Custos, preços e chances: `Asas.txt` na pasta do servidor, relido a cada 5 minutos (sem o arquivo valem os mesmos números).

## Regras

- As formas alcançadas e as asas caçadas ou compradas são para sempre, no personagem. As de conquista valem enquanto a conquista valer: a regra é conferida toda vez que as asas são mostradas. Se a conquista voltar, a escolha volta sozinha.
- A escolha fica em `DataServer\Asas\NN\<personagem>.txt` (a escolhida; as que tem, em bits; o brilho da aura e das asas 1 a 14; a aura mostrada). Um arquivo antigo, só com o primeiro número, continua valendo. Nada entra no save do personagem.
- Chat: `/asas_dados` e `/asa_usar N` (0 = sem asas). `/asa_fortalecer N` (0 = a aura) `/asa_fortalecer_gemas N`, `/asa_aura N` (a aura que os outros veem; 0 esconde, -1 a primeira) e `/asa_comprar N`. As respostas (`SN`, `SP`, `SA`, `S`, `SR`) estão no começo de `SrcServer/Asas.cpp`.
- As asas vão junto com a aura: `#PTAURA|personagem|aura|asas|brilho das asas|brilho da aura`. Um jogo antigo lê só a aura, e um servidor antigo não manda as asas: os dois continuam funcionando. Quem troca vê na hora; os outros, em até 20 segundos.
- Código do servidor: `SrcServer/Asas.cpp`. Nomes, história e bônus também estão no site (`src/game-page-site/asas-historia.js`).

## O desenho

- `ptgfx/ptgfx_aura.cpp`: desenho original, só por código, na mesma chamada de desenho das auras e com os mesmos limites (os 12 mais próximos; os 4 primeiros completos).
- `auravisual.cpp`, `PtAura_Body`: chamada por `smCHAR::Draw` logo depois do corpo, lê os ossos do quadro (quadril, pescoço e braços), por isso as asas acompanham andar, correr, atacar e montaria. Correndo, elas se fecham para trás. Morto ou invisível não mostra asas.
- **O bater não pode saltar**: a fase da batida é somada quadro a quadro (`WEARER.Flap`), nunca calculada como relógio x velocidade. A velocidade muda quando o personagem começa a andar, e o produto pulava dezenas de batidas de uma vez: era o tremor das asas. Pelo mesmo motivo a direção dos ombros e da coluna passa por um filtro (`Steady`), para as asas não chacoalharem a cada passo.
- Configurações > Auras vale para as duas: Sem auras, Leves ou Completas.
- `Module._PtWeb_WingPreview(n)` mostra as asas n só na tela do próprio jogador (o "experimentar" do Guarda-roupa); 0 volta às reais.
- As asas recebem a luz do mapa (hora do dia, clima, luzes perto), a névoa e fazem sombra no chão. `Module._PtWeb_LookLevel(n)` escolhe o brilho do que está sendo experimentado; -1 volta ao real.
