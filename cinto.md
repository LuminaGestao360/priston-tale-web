# O cinto bebe da mochila

Pedido do dono (2026-12-29): as poções de vida, mana e estamina dos atalhos 1, 2 e 3 têm de usar as que estão no inventário.
Antes só valia o que estava no cinto, que guarda poucas (2 por espaço sem armadura), e com o espaço vazio a tecla não fazia nada.

- Cada poção bebida do cinto é reposta na hora com uma igual da mochila. O número do cinto fica cheio e o da mochila desce.
- A tecla de um espaço vazio enche o espaço e bebe. Vale a última poção que esteve ali; se acabou, a de força mais próxima do mesmo
  tipo. Um espaço que nunca teve nada pega vida, mana e estamina, nesta ordem, sem repetir o que o cinto já tem.
- As duas mochilas contam. Nada é criado: o que entra no cinto sai da mochila, como no SHIFT+1, 2, 3 do jogo.
- Com item no cursor, troca, armazém, loja, loja pessoal ou mesa aberta, o cinto não é reposto. A próxima poção bebida repõe.
- A auto caça e a caminhada do Guia bebem direto da mochila quando o cinto não tem aquele tipo, e "desligar sem poção de vida" conta as duas.
- `_PtWeb_Belt` (botões do celular) diz, para um espaço vazio, o que a tecla pegaria da mochila.

Código: `src/sinbaram/sinPotionBelt.h` (incluído no fim de `sinInvenTory.cpp`), chamado em `KeyDown`, `sinUsePotion` e `AutoHunt.cpp`.
Só o cliente do navegador muda (`PT_WEB`). O server.exe não precisa ser compilado de novo.
