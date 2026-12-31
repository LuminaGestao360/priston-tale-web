# Entregas: o que o servidor deu ao jogador e ainda não está salvo

O personagem que vai para o disco é o último que o programa do jogador mandou. Tudo que ele recebia depois disso
(Distribuidor de Itens, loja, troca, prêmio, ouro) só existia na memória do servidor. Se a conexão caía antes do
salvamento seguinte, o que foi recebido sumia, e o preço já tinha sido cobrado.

`[project]/src/SrcServer/Entregas.cpp` guarda cada coisa entregue até um salvamento mostrar que ela chegou. Quando a
sessão termina (queda, saída ou servidor desligando), o que falta é colocado no personagem antes de gravar.

- **Itens**: voltam para a Bolsa 1 ou 2. Sem espaço, ficam em `DataServer\Entregas\<personagem>.dat`, o jogador é
  avisado quando entra, e eles voltam na saída seguinte em que houver lugar.
- **Ouro e poções**: nunca acima do que o servidor conta para o jogador, nem acima do que foi entregue.
- **EXP do Distribuidor**: volta para o Distribuidor.
- **Trocas**: os dois lados mudam de dono juntos, ou nenhum muda.
- **Servidor desligando**: cada personagem é conferido e gravado do mesmo jeito que numa saída normal.
- **Arquivo do personagem**: é trocado inteiro; uma falha no meio da gravação deixa o anterior.

O que foi devolvido fica anotado em `LogDebug\Entregas.log`, com conta, personagem e o código do item.

## Ao criar um jeito novo de dar algo ao jogador

- Ao lado de `rsAddInvenItem`, chame `Entrega_Item` com o item completo.
- Ao lado de `rsAddServerPotion` com quantidade positiva, chame `Entrega_Pocao`.
- Ouro por `AddServerMoney` e tudo que sai por `rsPutItem` já é anotado sozinho.
- A `Lojinha.cpp` (loja de quem está fora do jogo) desfaz a compra por conta própria: lá não se chama nada daqui.
