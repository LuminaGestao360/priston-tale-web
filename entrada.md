# Entrada: lista de personagens, escolha da classe e primeiros passos

No navegador, a página desenha os botões e os textos destas telas (site: `entrada.js`, `criacao.js`, `passos.js`). O jogo desenha os personagens e faz o trabalho. Sem a página nova, ou no jogo de Windows, valem as telas antigas do próprio jogo.

## Lista e classe (`HoBaram/HoOpening.cpp`, `HoLogin.cpp`)

| Função | O que faz |
|---|---|
| `_PtWeb_ListUi(1)` | A página assume: o jogo esconde os seus botões, quadros e avisos |
| `_PtWeb_ListState()` | `Module.ptList` = `{on, sel, busy, error, max, chars: [{i, name, level, job, clan}]}` |
| `_PtWeb_ListDo(o que, i)` | 1 escolhe, 2 entra, 3 apaga (a página já perguntou), 4 volta ao login |
| `_PtWeb_ClassPick(classe)` | Mostra a classe grande no meio, já na tela de criação; -1 volta à lista |

A escolha pula a tela das tribos. Carrega só o modelo da classe pedida, não os onze.

## Primeiros passos

- `_PtWeb_Lessons(1)` cala as lições do ajudante do jogo (`sinHelpPet.cpp`) enquanto a página ensina: a caixa ficava embaixo do aviso da página, com o OK fora de alcance. No celular elas não aparecem nunca, pelo mesmo motivo.
- `Module.ptStats.job` é a classe (1 a 11). A tela de pontos usa para dizer qual atributo dá dano a ela.

## Ir e caçar a partir de Pillai (`AutoHunt.cpp`, `GoRoute`)

Pillai e a Estrada do Vento só se tocam por um portal (`AddWarpGate`). O `AddGate` entre elas em `field.cpp` é um lugar inventado (-8508, -10576), que só serve para carregar o vizinho. O caminho ia para lá e deixava todo personagem novo de Pillai preso na beira da cidade. Agora, quando há portal entre os dois mapas, o caminho é o portal. Enquanto procura o caminho, o personagem espera parado em vez de andar reto.
