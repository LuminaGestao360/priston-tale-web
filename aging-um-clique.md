# Sheltoms do aging com um clique

Só o cliente do navegador muda (`PT_WEB`). O server.exe não precisa ser compilado de novo.

- Com o item na mesa de aging, "Colocar sheltoms" põe todos os que ele pede e que estão na mochila aberta. "Retirar" devolve todos. A janela (`mesa.js`, no site) mostra o que falta e o que está na outra mochila.
- O aging em si continua no botão do jogo, e o servidor confere tudo como sempre.

Cuidados para nenhum item sumir nem duplicar:

- A página só deixa o pedido. O jogo faz as mudanças no próprio quadro, com as mesmas funções do mouse.
- Cada sheltom só sai de um lugar depois de estar no outro.
- Se a mochila não tem lugar, o sheltom fica na mesa e a janela avisa. Nada cai no chão.
- Depois de apertar o +, os sheltoms já foram enviados ao servidor. "Retirar" fica travado até a mesa fechar, mesmo se a resposta demorar ou não vier.
- Com item no cursor, aging em andamento, troca, loja, loja pessoal ou armazém aberto, os pedidos são recusados.

Código: `src/sinbaram/sinAgingFill.h`, incluído no fim de `sinTrade.cpp` depois de `sinMixBook.h`, de onde usa a contagem de sheltoms.

# Falhar no aging

Até o +15 a peça nunca quebra. A falha tira 1 nível (65%) ou 2 (35%) nos casos em que antes destruía. Do +15 em diante ela ainda pode
quebrar, e só as pedras de proteção evitam. Quem decide é o servidor (`cAGING::AgingItem` em `sinbaram/sinTrade.cpp`, `AGING_SAFE`).
