# Missões padrão do jogo

As missões do próprio Priston Tale: as seis da Guia Ran (até o nível 39), as dos níveis 30, 55, 70, 80, 85 e 90, as duas de pontos por nível (Derik e o Mago Real) e a de Fury (100). Todas têm EXP, ouro e um item que serve para a classe, e as conversas estão em português. As trocas de classe não mudaram.

| Missão | Nível | O que pede | Item |
| --- | --- | --- | --- |
| O vigia exausto | 1 | levar o bolo ao guarda do Armazém | Núcleo de Teleporte e 15 poções de cada tipo |
| Marcas do medo | 1 | 5 Hopys ou Rabies | bracelete |
| Colina dos Duendes | 1 | 5 goblins | amuleto e dois anéis |
| Ameaça Imortal | 1 | 10 Esqueletos ou Corrompidos | luvas e botas +6 |
| Desafio Cíclope | 1 | 10 Ciclopes | armadura ou manto +6 |
| O Martelo Perdido | 1 | o martelo de Umph, dos Bargons | arma da classe +6 |
| Bargons de Navisko | 30 | 20 Bargons | escudo, esfera ou bracelete +6 |
| Teste da Caverna | 55 | 20 Muffins ou Abelhas Terríveis | arma da classe +6 |
| Guardiões do Templo Maldito | 70 | 10 Lordes Avelisk | armadura ou manto +6 |
| O selo de Pury | 80 | 10 Íncubos | amuleto e dois anéis |
| Lágrima de Kália | 85 | 10 Golens de Correntes | luvas e botas +6 |
| A defesa de Eura | 90 | 10 Metrons | melhor arma da classe para o nível +7 |
| A fúria de Fury | 100 | 50 + 100 monstros e duas lutas | arma da classe do nível 100 +8 |

Os pontos de atributo e de habilidade são os do jogo original. A Entrega de doces saiu: quem estava nela segue direto para a Colina dos Duendes.

## Como funciona

- **Prêmios**: `[project]/dist/server/MissoesBasicas.txt`, lido de novo a cada 5 minutos, com as regras em `[project]/src/SrcServer/Basicas.cpp`. As missões correm no programa do jogador; o servidor vê a missão terminada no personagem salvo (`dwLevelQuestLog` e `dwElementaryQuestLog`), por isso o jogo salva na hora em que ela termina.
- **Entrega**: os itens vão para o Distribuidor de Itens, no spec da classe e sem pedir atributos. As poções, o bracelete, o amuleto e os anéis da Ran saem na hora, na bolsa (`svrHaQuest.h`).
- **Quem já tinha terminado** recebe os itens ao entrar, uma vez, sem EXP nem ouro.
- **Uma vez por personagem**: as marcas ficam em `DataServer/Boas` e são movidas quando o personagem é apagado (`Guarda.cpp`).
- **Grupo**: a morte feita por alguém do grupo conta para quem está perto e tem a mesma missão. As caçadas com prazo das trocas de classe continuam individuais (`CheckPartyQuestKill`).
- **Lutas na arena** (Fury e Hestian): a vitória conta também quando o golpe mata de uma vez. Antes, quem vencia antes de o monstro gastar as 3 poções ficava preso na missão (`character.cpp`).
- **Monstros trocados**: Tufão não existe em nenhum mapa, e Ratoo, Grotesco e Punho de Ferro são raros ou estão fora do lugar que a missão diz. Os novos vivem nos mapas certos.
- **Conversas**: `tools/missoes-basicas/dialogos.txt` tem os textos e `gerar.py` escreve os `.sin` (cp1252, até 46 letras por linha). Depois, rode `manifest_add.py` para o `data_manifest.txt`.

A janela "Minhas missões" é `livro.js`, no site: os nomes e os prêmios de lá precisam acompanhar o `MissoesBasicas.txt`.

Os avisos do jogo (contagem, "Quer aceitar esta missão?") vêm de `Brazil/b_sinMsg.h`; o `English/e_sinMsg.h` é só do jogo em inglês.
