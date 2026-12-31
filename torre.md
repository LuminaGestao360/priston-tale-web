# Aeternum, a Torre do Infinito

Pedido do dono (27/12/2026): uma torre inspirada em Sword Art Online, com nome, história e visual próprios. Dez andares para começar, cada um mais difícil que o outro. Quem vence o chefe de um andar abre o próximo para o servidor inteiro.

## Como o jogador vê

- Uma torre de dez andares flutua no céu a leste de Ricarten. Embaixo dela, diante da pérgola do leste, ficam o **Elyon, Vigia da Torre**, que abre a janela, e o **Mural dos Heróis**: um pedestal baixo com um cristal, que abre a janela já nos nomes (o NPC `mural-torre`). O dono não quis um muro grande ali: tapava a vista da torre e dos portais. A janela também está no Menu (Aeternum, a partir do nível 20).
- No começo só o 1º andar está aberto. Qualquer um com o nível mínimo sobe, sozinho ou em grupo de até 6. Cada andar tem salas e um chefe no fim, só para aquele grupo.
- O chefe tem barras de vida. Quando uma está para acabar (menos de 15%), ele passa para a próxima, fica mais forte e chama guardas. Grupo de 3 ou 4 pessoas enfrenta uma barra a mais; de 5 ou 6, duas. Nenhum golpe tira mais de 8% de uma barra, para o mais forte do servidor também ter de lutar (`Masmorras_Damage`).
- **A torre mede quem sobe** (pedido do dono, 30/12/2026: "os mobs estão fracos demais, cada andar tem que ser um desafio"). Os monstros e o chefe usam a força do nível do andar. Com um grupo acima desse nível, sobem 60% da diferença até a média do grupo (`ForceLevel`), para cada andar continuar mais difícil que o anterior, e nunca ficam mais fracos do que eram no mapa (`Harden`). Um em cada seis é de elite (mais que o dobro da vida, bate 20% mais) e o guardião de sala tem cinco vezes a vida. Contra o chefe, cada amigo a mais reduz o dano de todos em cerca de um quarto a um terço.
- **O que cada chefe faz** (linha `rigor`, `BossGifts`): com guardas vivos ele leva só um terço do dano; com guardas vivos ele se cura; a cada 40 s a fúria cresce 8%; a cada 35 s chama mais guardas. O 1º andar tem só a proteção, o 10º tem os quatro. O grupo recebe um aviso quando o chefe aparece e quando os guardas caem.
- **Conquista** é a primeira vitória do servidor em um andar: abre o próximo para todos, avisa todo mundo, põe os nomes no Mural para sempre e dá o título "Herói do Nº Andar" (no último, "Conquistador da Aeternum"). Quem deu o Golpe Final ganha a arma da própria classe já melhorada (+10, e +15 no décimo) e o título "Golpe Final do Nº Andar".
- **Prêmios de cada conta**: a primeira vitória em cada andar sempre paga (20 + 10 x andar Lembranças, 10 + 3 x andar Plumas para a asa, baú e EXP). Depois, duas vitórias por dia pagam 10 Lembranças, 3 + andar Plumas, baú, itens do chefe e um sheltom para o Golpe Final. As outras valem pela aventura.
- Se há um GM no grupo é treino: sem prêmio, sem Mural e sem abrir andar.

| Andar | Nome | Chefe | Nível mínimo |
|---|---|---|---|
| 1 | Portão dos Andarilhos | Brontar, o Porteiro | 20 |
| 2 | Vila dos Sinos Mudos | Vorgan, Rei da Cripta | 35 |
| 3 | Ninho da Devoradora | Arakna, a Devoradora | 50 |
| 4 | Deserto do Rei Sepultado | Amenkar, o Rei Sepultado | 65 |
| 5 | Forja do Colosso | Titanus, Colosso de Ferro | 80 |
| 6 | Pico da Nevasca Eterna | Skadrun, o Inverno Vivo | 95 |
| 7 | Santuário Afundado | Thalassar, o Rei Afundado | 115 |
| 8 | Coração da Montanha | Ignarok, Senhor das Chamas | 128 |
| 9 | Jardim de Prisma | Prisma, Alma dos Cristais | 142 |
| 10 | Salão do Infinito | Aeternus, o Infinito | 160 |

## Onde está cada parte

- `tools/torre/gerar.py`: a tabela dos andares. Escreve `Torre.txt`, os chefes `GameServer/Monster/TA_*.inf` e as linhas deles no `MonsterLoad.txt`. Mude ali e rode de novo; não edite os arquivos gerados.
- `SrcServer/Masmorras.cpp`: um andar é a masmorra 200+N. As salas, as vidas, o relógio, as barras do chefe (`BossBars`) e quem deu o Golpe Final estão lá.
- `smLib3d/smStgObj.cpp` (`Marco`): os modelos `mv_*` são sempre testados para o desenho, e o que tem a torre aparece a até 80 quadros em qualquer nível de gráficos. Antes, no Mínimo e no Leve, a torre sumia até o jogador chegar perto.
- `SrcServer/Torre.cpp`: andares abertos, conquista, Mural, prêmios, títulos e as linhas `#PTDAILY|TOR|` da página (lista no começo do arquivo).
- `tools/multiverso/aeternum.py`: a torre e o mural em 3D. A torre (refeita em 30/12/2026: uma torre gótica única, da pedra flutuante até a coroa com o cristal) é partida em objetos de até 2800 faces, porque o jogo não aceita mais de 10.000 vértices num objeto. Ela vai dentro do `mv_ilha_gelo.smd` e o pedestal do Mural é o `mv_ilha_fogo.smd` inteiro (a ilha do fogo foi para o `mv_portal_fogo.smd`), que o jogo já carrega, então não precisa de programa novo no navegador.
- `tools/cidades/npc_cidades.py`: o lugar do Elyon. O NPC (`vigia-torre.npc`) usa o número 200, que abre a janela.
- Site: `src/game-page-site/torre.js` (janela, Mural e avisos), `torre-artes.js` (fotos dos andares) e o painel de `masmorras.js` (barras do chefe).

## Dados

`DataServer\Torre\torre.txt` guarda o andar aberto e os heróis; `DataServer\Torre\contas\` guarda, por conta, os andares vencidos e os prêmios do dia. Personagem apagado continua no Mural com um `*` no nome, para o próximo dono do nome não herdar o título.

GM: `/torre_abrir N` deixa os andares abertos até o N (sem mexer no Mural). Um GM entra em qualquer andar para treinar. `/masmorra_pular` dá a sala por vencida, para um GM treinar a seguinte (vale também nas Masmorras).

## Um andar novo

Uma linha em `ANDARES` de `gerar.py` (cabem 20), a foto em `torre-artes.js` e rodar os dois geradores. O 3D tem dez andares desenhados.

## Publicar

1. Juntar o PR do jogo e esperar o `server.exe` ficar pronto (uns 10 minutos).
2. Na VPS, um bloco só: `tools/cidades/atualizar.sh` (programa, Torre.txt, chefes e Elyon; reinicia o jogo) e `tools/multiverso/dados.sh` (torre em 3D).
3. Juntar o PR do site e clicar em Publicar no Lovable.
