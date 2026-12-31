# Efeitos ativos: cancelar premium, Presa, poção e Force

O jogador pode terminar um efeito antes da hora para usar outro. Precisa do server.exe novo, do programa da página novo e do site novo. Com um server.exe antigo nada disso aparece e tudo segue como antes.

## O que o jogador vê

- **Ícone do efeito** (coluna da esquerda, no computador): o balão diz "Clique para cancelar" e o clique abre a janela "Efeitos ativos".
- **Menu, "Efeitos ativos"** (computador, tablet e celular): a lista, o tempo que falta e o botão Cancelar.
- **Usar um item que bate com outro ativo**: em vez de só recusar, o jogo pergunta "Cancelar e usar o novo". O item da bolsa só é gasto depois que o servidor terminou o antigo.
- Sempre há uma confirmação. O tempo que falta se perde, não há devolução.

## Regras

- Dá para cancelar: drop, EXP, Presa e Super Presa, Recarga de Mana, Might of Awell, menos mana, menos vigor, Fênix, pets de aluguel, Force, Lâmina Fatal e Pergaminho de Desvio. A bênção de iniciante e os eventos não.
- **Um pacote (Bronze, Prata...) termina inteiro.** O código do pacote diz a força de cada metade; com uma metade só, a poção seguinte mudaria esse código e a metade barata ficaria forte como a cara.
- O estado do grupo não conta: cada personagem só olha os próprios efeitos.

## O teste com dois personagens em grupo (31/12/2026)

Um jogador achou que a Presa de Vampiro não ativava quando alguém do grupo já tinha uma. Na versão anterior, com dois personagens no mesmo grupo e no mesmo mapa, Presa, Recarga de Mana e Pacote Bronze ativaram nos dois ao mesmo tempo. O que enganava era o aviso de quem já tinha **a própria** Presa ligada: "Itens aliados não podem ser combinados". Agora ele diz "Você já tem um item deste tipo ativo". Também havia dois restos que deixavam o item "em uso" até o próximo login: o de um efeito que já tinha acabado e o de uma Presa recusada (`SyncEffects`).

## Por dentro

- Servidor: `SrcServer/Efeitos.cpp`. `/efeito_cancelar N` (1 a 13, os tipos de `nsPremiumItem`; 100 a Force) e `/efeito_dados`. Zera o tempo em `rsPLAYINFO`, que é o que vai para o save, e avisa o jogo com `smTRANSCODE_PREMIUMITEM_INIT`.
- Página: `#PTDAILY|EF|1|1,2` diz que o servidor conhece o comando e quais tipos vieram no mesmo pacote (0: nenhum).
- Jogo: fim de `sinbaram/HaPremiumItem.cpp` (`EndEffect`, `SyncEffects`, `EffectAt`, `PtEffects_Refused` e as funções `PtWeb_Effect*`). Os dois pergaminhos (101 e 102) só existem no programa do jogador e terminam ali.
- Site: `src/game-page-site/efeitos.js`.
