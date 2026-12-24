# Aparência do personagem (criação)

Na criação, o jogador escolhe o cabelo (os 13 da classe), a cor do cabelo (9), os olhos (7 cores e 20 desenhos) e uma marca no rosto (15). O personagem aparece grande no meio da tela e gira com o dedo ou o mouse.

- Os 13 cabelos são livres na criação (decisão do Paulo, 24/12/2026). As tinturas continuam na loja, para quem quer mudar depois.
- A cor escolhida vale para qualquer cabelo. **Beber uma tintura troca o cabelo e apaga a cor escolhida** (`ChangeHairModel`), para ninguém comprar um verde e receber um rosa. Olhos e marca continuam. Quem escolheu uma cor pode beber a tintura do próprio cabelo para voltar à cor original.
- Os olhos especiais são desenhos e nomes nossos (`EyeArt`). Não copie olhos, nomes ou símbolos de um anime conhecido: o jogo vende gemas e os donos podem mandar tirar.
- **Ver o futuro** (pedido do Paulo, da Bíblia): um botão mostra a classe como ela fica no nível 200, com a armadura e a arma Eternal e a cabeça do 5º rank do cabelo escolhido, dando um golpe de tempo em tempo. A página mostra junto o nome e o lema da Ordem da classe. É só na tela: ao criar ou voltar, o personagem volta ao normal antes.
- **Ocultar capacete**: no Guarda-roupa (`wardrobe.md`).
- As cabeças de evento (cabeçudo, bola de futebol) e os níveis da classe (1º a 5º rank) usam a mesma escolha.
- O Lanceiro usa máscara, então a tela só oferece a ele as marcas que ficam em volta dos olhos.
- Personagem criado antes disto fica igual ao que era.

## Onde fica salvo

No fim de `smCHAR_INFO::szModelName2` (o nome do arquivo da cabeça, `PtLook_Of` e `PtLook_Put` em `Aparencia.h`): o nome nunca passa de 31 letras das 60 que cabem ali. Vai com o personagem no save e para os outros jogadores, e **o server.exe não precisa mudar**. Tem de ser ali porque, de outro jogador, o servidor manda só os primeiros 192 bytes da estrutura (`smCHAR_INFO_QUICK_SIZE`), e quem estava perto via as cores originais quando a aparência ficava no fim dela. Bits: 0 a 3 cor do cabelo, 4 a 7 e 12 olhos, 8 a 11 marca, 13 capacete oculto, 14 e 15 livres, 16 a 31 uma assinatura (sem ela, tudo é ignorado). Zero em uma parte = como o artista desenhou.

A lista de personagens (antes de entrar) é montada pelo servidor em outra estrutura. `record.cpp` agora manda a aparência nela (`dwTemp[0]` e `[1]`); com um servidor mais antigo, a lista mostra as cores originais e o resto funciona igual. Um servidor de antes dos olhos 16 a 27 (bit 12) e do capacete oculto (bit 13) também mostra as cores originais **só na lista** para quem usa um deles.

## Como é desenhado

Nenhum arquivo novo de textura. `AparenciaPintura.cpp` pinta a textura da cabeça logo depois de ler o arquivo, e `Aparencia.cpp` guarda as pintadas (uma por textura e aparência, até 96) e as coloca no lugar só enquanto a cabeça daquele personagem é desenhada (`PtLook_Begin` e `PtLook_End` em `character.cpp`). Se o arquivo ainda está baixando, aparece a original por um instante.

Onde é cabelo e onde é rosto em cada uma das 104 texturas está em `tools/aparencia/cabecas.py`. Depois de mudar:

    python3 tools/aparencia/gerar.py            # refaz AparenciaMascaras.h
    python3 tools/aparencia/previa.py /tmp      # desenha rostos, cabelos, olhos e marcas com o código do jogo (e marcas.webp, para os botões do site)
    python3 tools/aparencia/olhos.py olhos.webp # os desenhos dos olhos para os botões do site

Um olho especial precisa de mais pontos do que há em muitas texturas (íris de 8 pontos): `PtLook_Enlarge` (`smTexture.cpp`) dobra a cópia pintada até 256, só para quem usa um desses olhos.

Uma cor ou marca nova entra no fim das listas de `AparenciaPintura.cpp`, porque o número fica no save, e na lista de `criacao.js` no site.

## A tela

O site desenha os botões (`src/game-page-site/criacao.js` lá) e o jogo desenha o personagem. `HoOpening.cpp`:

| Função | O que faz |
| --- | --- |
| `_PtWeb_CreateUi(1)` | o jogo não desenha os três rostos, o nome e os botões antigos |
| `_PtWeb_CreateSet(cabelo, cor, olhos, marca, giro, perto)` | aplica a escolha; -1 deixa como está |
| `_PtWeb_CreateState()` | preenche `Module.ptCreate` (`hairs`, `eyes` e `marks`: quantos cabelos, olhos e marcas este programa tem; `future`: 1 com o nível 200 na tela) |
| `_PtWeb_CreateFuture(1 ou 0)` | "Ver o futuro" (`PtCreate_Dress`, `HoLogin.cpp`), e de volta |
| `_PtWeb_CreateGo(1 ou 2)` | cria, ou volta às classes |

O nome vai por `_PtWeb_LoginName` (`login.md`). Uma página antiga, sem `criacao.js`, mostra a tela antiga.
