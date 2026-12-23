# Guia da Jornada: "Ir até" e "Ir e caçar"

O personagem anda sozinho até outro mapa, passando pelos portões entre mapas (os pontos de
`FieldGate` em `field.cpp`, onde andar adiante carrega o mapa vizinho), como um jogador segurando o
mouse. Só o cliente muda (`game.wasm`); o `server.exe` não precisa ser atualizado.

Código: fim de `[project]/src/AutoHunt.cpp` (`GoTo_Frame`, chamado no começo de `AutoHunt_Frame`).

- A rota é uma busca em largura pelos portões, refeita a cada segundo a partir do mapa onde o
  personagem está. Anda até o portão do próximo mapa; ao entrar no mapa de destino para e, em
  "Ir e caçar", liga a auto caça (nunca em cidade).
  Se os monstros nascem longe do portão, a página pergunta `/onde_cacar` (`Jornada.cpp`, resposta
  `#PTDAILY|ONDE|mapa|x|z`) e a caminhada segue até o lugar mais perto onde eles nascem.
- Mapas que só se alcançam por portal ou teleporte (masmorras) não têm rota a pé: a página avisa.
- Dentro do mapa o caminho até o portão é calculado (A* numa grade de 32 unidades, testando cada
  passo com o próprio teste de movimento do jogo, `CheckNextMove`), então ele contorna muros,
  cercas e prédios. A busca roda alguns ms por quadro; enquanto isso ele anda reto. Chegando ao
  portão, continua na mesma direção até o mapa vizinho carregar.
- Sem avanço por 3 s ele recalcula o caminho; sem caminho, dá um passo para o lado. Depois de
  6 tentativas desiste (`stuck`). Morrer também para a caminhada.
- Qualquer clique novo do jogador no jogo para a caminhada (no próprio jogo, venha de onde vier o
  "Ir até": Guia, Maré, Torneio), e a página também chama `PtWeb_GoToStop`.
- `PtWeb_GoDebug()` põe em `Module.ptGoDebug` a posição, o portão e o estado da busca.

Funções para a página (site `guia.js`):

| Função | O que faz |
| --- | --- |
| `PtWeb_GoToField(campo, caçar)` | Anda até `sField[campo]`. Devolve quantos mapas faltam, 0 se já está lá, -1 sem rota a pé |
| `PtWeb_GoToPoint(campo, x, z, caçar)` | O mesmo, e no mapa segue até o ponto (unidades do mapa): o chefe da Grande Caçada |
| `PtWeb_GoToStop()` | Para de andar |
| `PtWeb_Fields()` | `Module.ptFields[índice]` = arquivo de cada mapa, e o mapa atual em `Module.ptField` |

O jogo avisa a página: `Module.ptField` / `Module.ptFieldChanged(o)` ao trocar de mapa
(`idx`, `name`, `village`, `level`, `player`, `walking`) e `Module.ptGoToChanged({state})` com
`walking`, `arrived`, `noroute`, `stuck`, `dead` ou `stopped`.

## Livro de Missões (`PtWeb_Quests`)

`Module._PtWeb_Quests()` põe em `Module.ptQuests` o andamento das missões do próprio jogo e chama
`Module.ptQuestsChanged(o)`: `rank` (`sinChar->ChangeJob`, 0 = 1º rank ... 4 = 5º), `level`, `log`
(`sinQuest_levelLog`: bits 1 = nível 30, 2 = 55, 4 = 70, 8 = 80, 16 = 85, 32 = 90, 64 = 80 extra, 128 = 90 extra)
e `active` (pares "código da missão, estado" das missões em andamento, códigos de `sinQuest.h`).
A janela é `livro.js` no site; o texto das missões fica nela, escrito a partir dos textos do jogo.

## A walk that gets jammed

A path found is first walked in memory with the steps of a real character (`GpCheckPath`): a spot where it would jam is marked and the search starts again, before anyone moves. Why: the search tries longer steps, and some stairs and posts pass only those. A character that is jammed anyway leaves by the nearest turn that really leads somewhere (`GoFreeTurn`).

`GoTo_Frame` (`AutoHunt.cpp`) measures the place itself, not only the progress along the path: 4 seconds within 110 units is a jam. The spot ahead goes on a list the path search avoids (`GpBadX`), the character steps back and aside, and a new path is searched. After 10 jams on the same map the walk stops with "stuck". Why: the walk test and the real movement disagree at some posts and fences, and measuring only along the path made it search the same path for ever.
