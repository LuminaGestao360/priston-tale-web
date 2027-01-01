# Janelas do jogo onde o jogador quiser

O jogador arrasta as janelas para onde preferir (pedido do dono, 30/12/2026). A tela de arrumar é do site
(`src/game-page-site/mover.js`, "Organizar a tela", só no computador); aqui fica a parte do que o próprio jogo desenha.

| Função | O que faz |
| --- | --- |
| `_PtWeb_MoveUi(0, x, y)` | Move a barra de baixo com a bolsa, o status e as habilidades, que são desenhados em volta dela |
| `_PtWeb_MoveUi(1, x, y)` | Move as janelas da esquerda: loja, armazém, troca, aging, mix, fundição, lojinha |
| `_PtWeb_MoveUi(-1, 0, 0)` | Só pergunta: 1 se há uma janela da esquerda aberta |
| `_PtWeb_Hud`, `_PtWeb_HudTarget` | Minimapa, efeitos e retrato do alvo (`celular.md`) |

`x` e `y` são quantos pixels do jogo a peça anda a partir do lugar de sempre. O jogo corta o que sairia da tela
(`dsMoveX`, `dsMoveY` em `Drawsub.cpp`): o bloco da barra tem 800x200 e uma janela da esquerda vai de y 36 a 310.
O site repete essas medidas em `PIECES` de `mover.js`: mude as duas juntas.

## Como funciona

- **Desenho**: `dsMoveAdd`, no mesmo lugar que já centralizava a interface em tela larga (`widescreen.md`). O que é
  `dsARRAY_BOTTOM` anda com a barra; o que é desenhado do canto de cima só anda dentro de um `dsMoveLeftScope`.
- **Mouse**: `dsMoveCursor`, chamado por `dsMenuCursorPos`, devolve o ponto em que o mouse estaria com a janela no lugar
  de sempre. As áreas de clique do jogo não mudaram. Sobre o lugar vazio que a janela deixou não há janela: o clique
  vai para o mundo.
- **Caixa de informações do item**: `dsHudFit` traz a caixa inteira de volta quando ela sairia da tela.
- **Janela fechada**: ela espera fora da tela, à esquerda (x negativo). Com a janela movida, o que tem x negativo não é
  desenhado: sem isso, a janela Desfazer Mix aparecia ao lado da loja.
  Por isso a janela movida também não desliza (`ShowInterFace`, `sinSubMain.cpp`): aparece e some inteira. Deslizando,
  cada peça só era desenhada depois de passar de x 0, e os itens da loja apareciam antes da janela.
  Bolsa, status e habilidades fechados esperam abaixo da tela: com a barra movida, o que começa ali também não é desenhado.
- `dsMoveOn` liga isso só em volta do `sinDraw`.
- A caixa de ressuscitar (Campo, Cidade, Sair) é desenhada dentro de `cSHOP::Draw`, mas não é da loja: ela fica sempre no
  meio (`dsMoveLeftScope Fixed( 0 )`). Sem isso ela andava com a loja e os cliques ficavam no lugar antigo.
- A caixa "Detalhes da Loja" (`MyShopExpBox`, a pergunta da Loja Pessoal) também fica sempre no lugar dela, no desenho, no
  texto e no mouse (`sinTopWindowAt`). Sem isso a moldura ficava e o texto e os botões Sim e Não andavam com a loja, sem clicar.

## Regra

Desenho e mouse andam sempre juntos. Uma janela nova da esquerda precisa do `dsMoveLeftScope` no desenho e no texto
(`sinMain.cpp`) e de entrar em `dsLeftOpen`. Sem chamar `_PtWeb_MoveUi` tudo fica onde sempre esteve.
