# Guia da Jornada: "Ir até" e "Ir e caçar"

O personagem anda sozinho até outro mapa, passando pelos portões entre mapas (os pontos de
`FieldGate` em `field.cpp`, onde andar adiante carrega o mapa vizinho), como um jogador segurando o
mouse. Só o cliente muda (`game.wasm`); o `server.exe` não precisa ser atualizado.

Código: fim de `[project]/src/AutoHunt.cpp` (`GoTo_Frame`, chamado no começo de `AutoHunt_Frame`).

- A rota é a mais barata entre portões, portais (`WarpGate`, os das masmorras e cavernas) e, a partir do mapa de
  agora, a viagem grátis do Atlas para as cidades, quando ela poupa mais de dois mapas (`GoSearch`). É refeita a cada segundo a partir do mapa onde o
  personagem está. Anda até o portão do próximo mapa; ao entrar no mapa de destino para e, em
  "Ir e caçar", liga a auto caça (nunca em cidade).
  Se os monstros nascem longe do portão, a própria caça vai até eles (`SeekNext`, `autohunt.md`), venha a viagem de
  onde vier (Guia, Maré, Ordem, Contratos).
- Nunca passa por mapa acima do nível do personagem, nem termina nele: `sField.LimitLevel` e `FieldLimitLevel_Table`,
  o maior dos dois. Se só o nível impede, devolve -2 e `PtWeb_GoNeed()` diz o nível pedido. Antes ele andava dez mapas
  e parava na frente de um portão fechado.
- No portal, para em cima dele e espera (o jogo só deixa usar outro 3 s depois). No portão de um mapa que ainda está
  carregando, espera o chão aparecer, em vez de contar como preso.
- No caminho ele toma as poções do cinto, com os limites da auto caça.
- Dentro do mapa o caminho até o portão é calculado (A* numa grade de 32 unidades, testando cada
  passo com o próprio teste de movimento do jogo, `CheckNextMove`), então ele contorna muros,
  cercas e prédios. A busca roda alguns ms por quadro; enquanto isso ele anda reto. Chegando ao
  portão, segue reto além dele, ao longo do parapeito se bater em um, e depois
  de volta ao portão e em outros ângulos (`GoCrossBack`), até sair de cima do mapa antigo; só
  depois de dez batidas procura o caminho até onde nascem monstros do mapa vizinho (`GoCross`). A divisa nem sempre fica no portão: na ponte do Jardim da Liberdade ela está a mais de 160, e o personagem
  ia e voltava ali até desistir.
- A busca vê 8192 unidades em volta. Se não chega perto do portão, é refeita com células do dobro (`GpCell`), que cobrem
  o mapa inteiro: na Vila Ruinen o caminho dá a volta por fora dessa caixa, e o personagem parava num beco sem saída.
- Sem avanço por 3 s ele recalcula o caminho; sem caminho, dá um passo para o lado. Depois de
  6 tentativas usa uma vez a viagem grátis para uma cidade e segue dali (`GoGiveUp`); sem ela, desiste (`stuck`). Morrer também para a caminhada.
- Qualquer clique novo do jogador no jogo para a caminhada (no próprio jogo, venha de onde vier o
  "Ir até": Guia, Maré, Torneio), e a página também chama `PtWeb_GoToStop`.
- `PtWeb_GoDebug()` põe em `Module.ptGoDebug` a posição, o portão e o estado da busca.

Funções para a página (site `guia.js`):

| Função | O que faz |
| --- | --- |
| `PtWeb_GoToField(campo, caçar)` | Anda até `sField[campo]`. Devolve quantos mapas faltam, 0 se já está lá, -1 sem caminho, -2 falta nível |
| `PtWeb_GoNeed()` | O nível pedido pelo último mapa recusado |
| `PtWeb_GoRoutes()` | `Module.ptGoRoutes[campo]` = o que `PtWeb_GoToField` devolveria para cada mapa |
| `PtWeb_GoToPoint(campo, x, z, caçar)` | O mesmo, e no mapa segue até o ponto (unidades do mapa): o chefe da Grande Caçada |
| `PtWeb_GoToStop()` | Para de andar |
| `PtWeb_Fields()` | `Module.ptFields[índice]` = arquivo de cada mapa, e o mapa atual em `Module.ptField` |

O jogo avisa a página: `Module.ptField` / `Module.ptFieldChanged(o)` ao trocar de mapa
(`idx`, `name`, `village`, `level`, `player`, `walking`) e `Module.ptGoToChanged({state, target, hunt, need})` com
`walking`, `arrived`, `noroute`, `level`, `stuck`, `dead` ou `stopped`.

## Livro de Missões (`PtWeb_Quests`)

`Module._PtWeb_Quests()` põe em `Module.ptQuests` o andamento das missões do próprio jogo e chama
`Module.ptQuestsChanged(o)`: `rank` (`sinChar->ChangeJob`, 0 = 1º rank ... 4 = 5º), `level`, `log`
(`sinQuest_levelLog`: bits 1 = nível 30, 2 = 55, 4 = 70, 8 = 80, 16 = 85, 32 = 90, 64 = 80 extra, 128 = 90 extra)
e `active` (pares "código da missão, estado" das missões em andamento, códigos de `sinQuest.h`).
A janela é `livro.js` no site; o texto das missões fica nela, escrito a partir dos textos do jogo.

## A walk that gets jammed

A path found is first walked in memory with the steps of a real character (`GpCheckPath`): a spot where it would jam is marked and the search starts again, before anyone moves. Why: the search tries longer steps, and some stairs and posts pass only those. A character that is jammed anyway leaves by the nearest turn that really leads somewhere (`GoFreeTurn`).

`GoTo_Frame` (`AutoHunt.cpp`) measures the place itself, not only the progress along the path: 4 seconds within 110 units is a jam. The spot ahead goes on a list the path search avoids (`GpBadX`), the character steps back and aside, and a new path is searched. After 10 jams on the same map the walk stops with "stuck". Why: the walk test and the real movement disagree at some posts and fences, and measuring only along the path made it search the same path for ever.

Monsters and people do not stop the walk: `GoTo_Frame` sets `OverLapPosi`, the game's own state of two characters that already overlap. Why: they are walls for a character, and the search does not know them, so one standing on a narrow way held the whole trip.
