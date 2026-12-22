# Receitas na mesa de mix

Só o cliente do navegador muda (`PT_WEB`). O server.exe não precisa ser compilado de novo.

- Com a mesa de mix aberta, o jogo entrega à página do site a lista de receitas e quantos sheltoms o jogador tem. A janela "Receitas de mix" (`mesa.js`, no repositório do site) mostra as que ele já pode fazer e o que falta nas outras.
- As receitas saem da `sCraftItem_Info`, a mesma tabela que o servidor compara em `MixingItem()`. **Mudou uma receita na tabela, a janela muda junto** (basta compilar o cliente).
- Quando duas linhas pedem os mesmos sheltoms para o mesmo tipo de item, vale a primeira, como no servidor. A janela mostra só ela.
- As receitas marcadas para itens 150 a 200 aparecem separadas, porque só valem para eles.
- Esta parte só lê. Nenhum item sai do lugar.

Código: `src/sinbaram/sinMixBook.h`, incluído no fim de `sinTrade.cpp`. As funções e o formato estão no começo do arquivo.
