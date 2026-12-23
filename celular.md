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

Medido com 60 ms de atraso: um monstro novo parava o jogo 4,7 s; agora nada. Chegar num mapa parava
7,1 s; com os vizinhos já baixados, 0,5 s. A primeira entrada no jogo ainda precisa baixar o mapa.

**Troca de mapa travada**: `timeKillEvent` esperava a thread da música na thread principal, que é
justamente quem a música espera. Agora só avisa a thread para parar (`web/ptwin/src/ptwin_mm.cpp`).

## Bolsa pelo toque (`sinbaram/sinTouchBag.h`, site `bolsa.js`)

- `Module._PtWeb_BagInfo()` escreve em `Module.ptBagInfo` a página e o conjunto de armas abertos.
- `Module._PtWeb_BagItem(x, y, perto)` acha o item naquele ponto da tela de 800x600.
- Dois toques seguidos usam o item (montaria, poção, globo) ou equipam.

## Figuras das habilidades nos botões

`Module._PtWeb_SkillKeys()` escreve em `Module.ptSkillKeys` as 8 habilidades de F1 a F8:
`{file, name, ready}` ou `null`. Só chame depois de `Module.ptFrames > 0`.
