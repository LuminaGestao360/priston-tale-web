# Aparência do personagem (criação)

Na criação, o jogador escolhe o cabelo (6 grátis por classe), a cor do cabelo (9), a cor dos olhos (7) e uma marca no rosto (6). O personagem aparece grande no meio da tela e gira com o dedo ou o mouse.

- Os cabelos 7 a 13 de cada classe continuam só na loja.
- A cor escolhida vale para os seis cabelos grátis. **Um cabelo da loja aparece com as cores com que foi vendido**, para ninguém comprar um verde e receber um rosa. Olhos e marca continuam com qualquer cabelo.
- As cabeças de evento (cabeçudo, bola de futebol) e os níveis da classe (1º a 5º rank) usam a mesma escolha.
- O Lanceiro usa máscara, então a tela só oferece a ele as marcas que ficam em volta dos olhos.
- Personagem criado antes disto fica igual ao que era.

## Onde fica salvo

No fim de `smCHAR_INFO::szModelName2` (o nome do arquivo da cabeça, `PtLook_Of` e `PtLook_Put` em `Aparencia.h`): o nome nunca passa de 31 letras das 60 que cabem ali. Vai com o personagem no save e para os outros jogadores, e **o server.exe não precisa mudar**. Tem de ser ali porque, de outro jogador, o servidor manda só os primeiros 192 bytes da estrutura (`smCHAR_INFO_QUICK_SIZE`), e quem estava perto via as cores originais quando a aparência ficava no fim dela. Bits: 0 a 3 cor do cabelo, 4 a 7 olhos, 8 a 11 marca, 12 a 31 uma assinatura (sem ela, tudo é ignorado). Zero em uma parte = como o artista desenhou.

A lista de personagens (antes de entrar) é montada pelo servidor em outra estrutura. `record.cpp` agora manda a aparência nela (`dwTemp[0]` e `[1]`); com um servidor mais antigo, a lista mostra as cores originais e o resto funciona igual.

## Como é desenhado

Nenhum arquivo novo de textura. `AparenciaPintura.cpp` pinta a textura da cabeça logo depois de ler o arquivo, e `Aparencia.cpp` guarda as pintadas (uma por textura e aparência, até 96) e as coloca no lugar só enquanto a cabeça daquele personagem é desenhada (`PtLook_Begin` e `PtLook_End` em `character.cpp`). Se o arquivo ainda está baixando, aparece a original por um instante.

Onde é cabelo e onde é rosto em cada uma das 104 texturas está em `tools/aparencia/cabecas.py`. Depois de mudar:

    python3 tools/aparencia/gerar.py            # refaz AparenciaMascaras.h
    python3 tools/aparencia/previa.py /tmp      # desenha rostos.png e cabelos.png com o código do jogo

Uma cor ou marca nova entra no fim das listas de `AparenciaPintura.cpp`, porque o número fica no save, e na lista de `criacao.js` no site.

## A tela

O site desenha os botões (`src/game-page-site/criacao.js` lá) e o jogo desenha o personagem. `HoOpening.cpp`:

| Função | O que faz |
| --- | --- |
| `_PtWeb_CreateUi(1)` | o jogo não desenha os três rostos, o nome e os botões antigos |
| `_PtWeb_CreateSet(cabelo, cor, olhos, marca, giro, perto)` | aplica a escolha; -1 deixa como está |
| `_PtWeb_CreateState()` | preenche `Module.ptCreate` |
| `_PtWeb_CreateGo(1 ou 2)` | cria, ou volta às classes |

O nome vai por `_PtWeb_LoginName` (`login.md`). Uma página antiga, sem `criacao.js`, mostra a tela antiga.
