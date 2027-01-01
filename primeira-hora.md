# A primeira hora do jogador novo

Das 40 contas criadas no beta, 2 ou 3 continuaram. Jogando do zero, no celular, em 2026-12-26:
- o personagem nascia sem arma, sem armadura e com a bolsa vazia, batendo com as mãos;
- depois da cena do dragão ficava parado na praça: 79 s andando até o portão e mais 34 s até o primeiro monstro;
- no mapa de nível 1 nasciam goblins de nível 14 (130 de vida, golpe de 9 a 16). A auto-caça ia neles: morte no nível 4, menos de
  dois minutos depois do primeiro monstro;
- a morte abria três ícones minúsculos e devolvia à cidade, com tudo para andar de novo;
- ao mesmo tempo apareciam o cartão do beta, o da carta, três linhas de chat e "7 itens para receber", um deles sem caber na bolsa.

## O que mudou
| Momento | Agora | Onde |
| --- | --- | --- |
| Nascer | arma, armadura, botas, luvas e poções no corpo e no cinto | `KitNivel.txt` (linhas `0`), `Boas.cpp` `GiveStart` |
| Criar o personagem | um filme de 18 s enquanto o mundo carrega | `filme.js` |
| Depois do dragão | a pé até os monstros fáceis, por uma trilha dourada no chão; "Me leve" anda por ele e "Pular" tira tudo (2026-12-28; antes era uma viagem direta) | `trilha.md`, `passos.js` |
| Os dois primeiros mapas | sem os goblins de nível 14 | `fore-1.ase.spm`, `Forever-Fall-01.ase.spm` |
| Cair até o nível 14 | levanta no lugar em 4 s, com a vida cheia, sem menu e sem perder EXP (fora dos mapas de PVP, do castelo e das salas) | `PtBeginnerRises` (`netplay.cpp`), `character.cpp` |
| Cair até o nível 40 | não custa EXP nem ouro e não gasta o pergaminho de ressurreição. Antes a queda levava 3% da EXP do nível e 3% do ouro desde o 11, e mais 1% ao levantar no campo (2027-01-01) | `PtFallIsFree` (`playsub.cpp`) |
| Subir de nível | aviso grande com o próximo equipamento, até o 20 | `descobertas.js` (`GEAR`, igual ao `KitNivel.txt`) |
| Níveis 7 e 10 | arma nova; arma e armadura | `KitNivel.txt` |
| Nível 5 | a carta da caixinha do dia (era no 12): o motivo para voltar amanhã | `Cartas.txt` carta 60 |
| Até o nível 5 ou 10 | o Distribuidor e o cartão do beta esperam; o ouro do beta chega no 20, quando cabe | `distribuidor.js`, `beta.js`, `Beta.cpp` |
| Janelas e Guia | os pedidos automáticos das janelas não contam mais como conversa. Antes, uma dúzia deles na entrada calava o personagem e o Guia, os prêmios e as janelas paravam de atualizar | `IsPageCommand` (`netplay.cpp`) |

A fila de envio do servidor (`smwsock.cpp`) é uma só para todos os jogadores e, cheia, apaga o pacote mais antigo, mesmo sendo um item.
Cada entrada no jogo gera perto de 300 linhas de uma vez: com 1024 lugares, quatro entradas juntas já podiam perder prêmio. Agora são 8192.

A viagem direta (`PtWeb_FirstTrip`, só para páginas antigas) vale na cidade e até o nível 3. O lugar onde ela chega é um ponto onde os monstros nascem (`.spp`).

## Na VPS
`tools/primeira-hora/atualizar.sh`: `server.exe`, os dois mapas, `KitNivel.txt` e as listas do pacote `lembrancas`. O `tools/noite` o chama no fim.

## Medir
A página do dono `/onde-param` mostra quem chega aos níveis 5, 10 e 20 e quem volta. Compare só as contas criadas depois desta mudança.

## Conferido em 2026-12-26 (cópia do jogo na nuvem, celular e computador)
Lutador, Mago e Arqueira (esta no computador): chegada à caça, equipamento, vida cheia, queda, avisos de nível, kit do 7.
Fora do teste: o servidor da VPS e as outras oito classes.
