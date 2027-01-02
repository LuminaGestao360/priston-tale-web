# Celular: carregamento e controles pelo toque

## Nada para o jogo para carregar

O jogo lê os arquivos na hora em que precisa deles. No navegador, um arquivo que ainda não chegou
fazia o jogo parar até o download terminar. Agora quem precisa do arquivo **pede e continua**:

- **Regra geral (`PtFs_Want`)**: devolve se o arquivo já está pronto; se não, começa o download por trás.
  Quem chama tenta de novo depois. Nunca abra direto um arquivo que pode não ter chegado.
- **Sons** (`srcsound/Dxwav.cpp`, `effectsnd.cpp`): o som que ainda não chegou fica mudo na primeira vez.
  A música do mapa espera em silêncio e começa quando chega.
- **Ícones de item** (`sinbaram/sinItemWant.h`, `sinWantItemImage(CODE)`): bolsa, loja, armazém, troca e
  mercado pedem as figuras por trás. Um item no chão já pede o seu ícone da bolsa.
- **Mapas vizinhos**: `Module.ptField.near` traz os arquivos dos mapas ligados ao atual. O site
  (`preload.js`) baixa esses arquivos com calma, 8 s depois de chegar, e a troca de mapa quase não espera.

- **Efeitos das habilidades**: o efeito abria seus arquivos na hora do golpe e o jogo parava. Agora, ao entrar no
  mundo, `PtFs_WarmTick` (`ptwin_fs.cpp`) pede por trás os roteiros e as formas de todos os efeitos (uns 15 MB, que
  o efeito não pode dispensar). Uma figura de efeito que ainda não chegou fica transparente e entra quando chega
  (`smTexture.cpp`, `PtTex_Later`). O site (`preload.js`, `SKILL_DIRS`) guarda figuras e sons no aparelho, com calma.
  Medido: 172 habilidades seguidas sem esperar nenhum arquivo.
- **Shaders** das auras e do clima: montados na tela de carregamento (`PtGfx_AuraPrepare`, `PtGfx_WeatherPrepare`),
  e não quando a primeira aura aparece.

Medido com 60 ms de atraso: um monstro novo parava o jogo 4,7 s; agora nada. Chegar num mapa parava
7,1 s; com os vizinhos já baixados, 0,5 s. A primeira entrada no jogo ainda precisa baixar o mapa.

**Troca de mapa travada**: `timeKillEvent` esperava a thread da música na thread principal, que é
justamente quem a música espera. Agora só avisa a thread para parar (`web/ptwin/src/ptwin_mm.cpp`).

## Bolsa pelo toque (`sinbaram/sinTouchBag.h`, site `bolsa.js`)

- `Module._PtWeb_BagInfo()` escreve em `Module.ptBagInfo` a página e o conjunto de armas abertos.
- `Module._PtWeb_BagItem(x, y, perto)` acha o item naquele ponto da tela de 800x600.
- Dois toques seguidos usam o item (montaria, poção, globo) ou equipam.
- Com a loja de um NPC aberta, um toque mostra o botão Vender e dois toques vendem. No computador, o botão direito vende.
  O jogo diz isso em `ptBagInfo.shop` e `ptBagItem.sell`. Itens valiosos (envelhecidos, nível 41 ou mais, cristais) perguntam antes.

## Habilidades nos botões F1 a F8 (`AutoHunt.cpp`, site `botoes.js` e `mobile.js`)

No jogo original uma habilidade vai para uma tecla segurando o botão direito do mouse em cima dela e
apertando F1 a F8. Com o dedo isso não existe, então o jogo oferece à página:

- `Module._PtWeb_SkillKeys()`: escreve em `Module.ptSkillKeys` as habilidades aprendidas que se usam:
  `{code, name, file, point, key, ready}` (`key` 0 sem tecla, `ready` 0 recarregando). `hand` diz em que botão do mouse a habilidade está (1 esquerdo, 2 direito) e `charge` quanto dela já recarregou, de 0 a 100: a HUD Multiverso do site (`hud-multiverso.js`) usa os dois. `Module.ptSkillHands` avisa que o programa os manda.
- `Module._PtWeb_SkillKeySet(code, tecla)`: põe a habilidade na tecla (1 a 8); `code` 0 esvazia.
  Fica salvo no personagem, como sempre.
- `Module._PtWeb_SkillButton(tecla)`: usa a habilidade. Devolve 0 tecla vazia, 1 precisa de um alvo
  (a página chama `_PtWeb_Attack(2, raio)`), 2 usada na hora (buff, cura, área em volta), 3
  recarregando, 4 não funciona na cidade. A magia sai no próximo passo do jogo, porque uma função
  chamada pela página não pode abrir arquivos.

Só chame depois de `Module.ptFrames > 0`.

## Sem cursor de mouse

`Module._PtWeb_HideCursor(1)` faz o jogo não desenhar o cursor (`DrawCursor`, `sinSubMain.cpp`); 0 volta a
desenhar. O site liga isso no toque e desliga se um mouse de verdade se mexer. Na loja, o formato do cursor dizia
que o jogo esperava um item: agora o jogo avisa a página com `Module.ptCursorMode(n)` (`SIN_CURSOR_SELL`, `_BUY`,
`_REPAIR`) e ela escreve "Toque no item para vender", "comprar" ou "consertar".

## Pegar, falar, largar, pontos e Teleport Core (`AutoHunt.cpp`, `sinTouchBag.h`, site `toque.js`)

Os botões ficam no site (`src/game-page-site/toque.js` e `bolsa.js`); aqui ficam só as funções que eles chamam.

A página só pede. O jogo atende no passo seguinte com o mesmo código do clique, então nível, preço, bloqueios e
conferências do servidor continuam valendo.

| Função | O que faz |
| --- | --- |
| `_PtWeb_GroundNames(1/0)` | Mostra os nomes dos itens no chão, como a tecla A |
| `_PtWeb_Ground(raio)` | `Module.ptGround` = `[{id, code, name, dist}]` |
| `_PtWeb_GroundPick(id, code)` | Anda até o item e pega |
| `_PtWeb_Npcs()` | `Module.ptNpcs` = `[{id, name, dist, x, z}]`, só os NPCs perto do personagem |
| `_PtWeb_NpcTalk(id)` | Anda até o NPC e fala com ele |
| `_PtWeb_Warps()` | Com o mapa do Teleport Core aberto, `Module.ptWarps` = `[{id, name, level, cost, here, ok}]`; -1 fechado |
| `_PtWeb_WarpPick(id)` | Escolhe o destino (o jogo ainda pergunta sim ou não); -1 fecha o mapa |
| (as mesmas duas) | O item Teleport Core abre outra janela, com 7 páginas: ids a partir de 300, nome vazio e o número do mapa em `field`. A página põe o nome e o devolve em `Module.ptWarpName` para a pergunta |
| `_PtWeb_Stats()` | `Module.ptStats` = `{free, str, spi, tal, agi, hea, level}` |
| `_PtWeb_StatAdd(1 a 5, quantos)` | Gasta pontos, um por passo do jogo, até 50 por pedido |
| `_PtWeb_BagDrop(id, code)` | Larga o item de `_PtWeb_BagItem`. `Module.ptBagDrop`: 1 feito, 0 não pode |

Com o dedo (`PtTouchCursor`), o item pego do chão vai direto para a bolsa mesmo com ela aberta (`sinSetInvenItem`). Antes ficava
preso no ponteiro, que no celular não aparece: nada mais era pego e a câmera não virava. Fechar a bolsa com um item na mão
guarda o item (`TouchBag_Frame`). Com o mouse nada mudou.

Pegar e falar dão a volta nas paredes: com um muro no meio, o personagem segue o caminho do Guia (`GoToTouch`) e o clique vem no fim. Um toque do jogador na tela cancela. Parado 4 s sem
chegar (item dentro de um arbusto), o jogo desiste e chama `Module.ptTouchBlocked()`.

## O HUD pela página (`PaginaHud.cpp`, site `hud.js` e `mobile.js`)

No celular e no tablet o jogo cede à página a barra de baixo e o canto do minimapa. As bolsas e janelas continuam
desenhadas pelo jogo; o site só as amplia (transformação CSS no canvas, o toque continua certo).

| Função | O que faz |
| --- | --- |
| `_PtWeb_Hud(bits, buffX, buffY, mapX, mapY)` | `bits` 1: sem a barra de baixo enquanto nenhuma janela do jogo está aberta (ela volta com a bolsa, o status ou as habilidades). 2: a página escreve o nome do lugar, o jogo não. `buffX/Y`: quanto os ícones de efeitos andam. `mapX/Y`: canto do minimapa em pixels do jogo, -1 o lugar de sempre |
| `_PtWeb_Vitals()` | `Module.ptVitals` = `{hp, hpMax, mp, mpMax, sp, spMax, exp (0 a 99999), level, open, points, skillPoints, field, name}` |

`open` soma o que está aberto: 1 bolsa, 2 status, 4 habilidades, 8 loja, 16 troca, 32 armazém, 64 outra janela que toma
os cliques, 128 minimapa ligado, 256 item na mão, 512 conversa com um NPC (o retrato grande), 1024 o mapa grande.

No canto do minimapa ficava também o retrato pequeno do alvo: `_PtWeb_HudTarget(x, y)` diz o meio dele em pixels do
jogo. `_PtWeb_EndTalk()` encerra a conversa com o NPC, como sair andando.
`_PtWeb_BigMap(1/0)` abre e fecha o mapa grande, o mesmo do clique duplo no minimapa.

Sem chamar `_PtWeb_Hud` nada muda. No computador só chama quem esconde a HUD ou move as peças (`janelas.md`).

## Habilidades em português

`Brazil/b_sinSkill_Tier5.h` tem nome e texto das 92 habilidades que a tabela brasileira nunca teve (5ª classe e as três
classes novas). `Brazil/b_SkillLabels.h` traduz as linhas de baixo ("Duração:") que essas habilidades trazem escritas no
código. O site lê os nomes daí (`scripts/game-classes/build.mjs`).
