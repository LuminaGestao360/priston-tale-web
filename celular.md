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
  `{code, name, file, point, key, ready}` (`key` 0 sem tecla, `ready` 0 recarregando).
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
