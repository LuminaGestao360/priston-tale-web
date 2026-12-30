# Vender em lote e pontos de 10 em 10

Só o cliente do navegador muda (`PT_WEB`). O server.exe não precisa ser compilado de novo.

## Vender tralhas

Com a loja de um NPC aberta, o site mostra o botão "Vender tralhas" em cima da bolsa (`vender.js`). A janela lista o que a loja compra, itens iguais numa linha só, das duas mochilas, com o preço. Um clique vende tudo o que estiver marcado.

- **Já vem marcado:** arma, armadura e acessório comum, sem aging nem mix, de nível 40 ou menos e pelo menos 10 níveis abaixo do personagem, ou de qualquer nível pelo menos 20 abaixo. Joias nunca vêm marcadas.
- **Sheltoms, pedras e minérios:** o jogador marca uma vez e o site lembra do tipo na próxima venda.
- **Não entram na lista:** o que está vestido, poções, trajes, montarias, itens de missão, de evento, com prazo ou da loja de gemas. O que a loja compra e ficou de fora continua saindo com o botão direito, um por um.
- A venda usa a mesma função do clique (`cSHOP::SellItemToShop`), um item por vez: o próximo só sai depois que o servidor paga o anterior. Se ele não responder em 6 segundos, a venda para. O preço é o de sempre, calculado pelo servidor.
- Fechar a loja, ou o botão Parar, interrompe. O que não foi vendido fica na bolsa.

Código: `src/sinbaram/sinBagSell.h`, incluído no fim de `sinInvenTory.cpp`; a resposta do servidor chega por `BagSell_Paid` (`netplay.cpp`).

## Pontos de 10 em 10

- Na janela de status (tecla C), o site mostra "Pontos por clique: +1 | +10" (`pontos.js`, `_PtWeb_StatStep`). Com +10, cada clique na seta gasta 10 pontos, ou o que sobrar.
- Segurar **B** e clicar também gasta 10. Antes isso só funcionava em modo GM.
- A seta da última linha desfaz o último clique inteiro, até 5 cliques, enquanto a janela está aberta. Agora funciona também quando os pontos acabaram.
- No celular nada muda para quem joga: a janela "Pontos de atributo" já tem +1, +5 e +10.

Código: `StatPointClick`, em `src/sinbaram/sinCharStatus.cpp`.
