# Organizador de inventário

Só o cliente do navegador muda (`PT_WEB`). O server.exe não precisa ser compilado de novo.

- O botão "Organizar" (`organizar.js`, no site) arruma a mochila aberta: armas, escudos e orbes, armaduras, peças pequenas, joias, outros, sheltoms e poções. Poções iguais viram uma pilha só, como ao soltar uma sobre a outra.
- Itens vestidos, o cinto e as peças de quebra-cabeça não se mexem. A outra mochila também não.
- Ele só muda a posição (x, y) em que o item aparece. Nenhum item é copiado nem troca de número na lista.
- As novas posições são calculadas antes, à parte. Se um item não coubesse, nada mudaria.
- Fica travado com item no cursor e com mesa, troca, loja, loja pessoal ou armazém aberto.
- A ordem é gravada junto com o personagem, na próxima gravação do jogo, como quando se arruma com o mouse. Fechar a aba antes disso só desfaz a arrumação.

Código: `src/sinbaram/sinBagSort.h`, incluído no fim de `sinInvenTory.cpp`.
