# Guia da Jornada: "Ir até" e "Ir e caçar"

O personagem anda sozinho até outro mapa, passando pelos portões entre mapas (os pontos de
`FieldGate` em `field.cpp`, onde andar adiante carrega o mapa vizinho), como um jogador segurando o
mouse. Só o cliente muda (`game.wasm`); o `server.exe` não precisa ser atualizado.

Código: fim de `[project]/src/AutoHunt.cpp` (`GoTo_Frame`, chamado no começo de `AutoHunt_Frame`).

- A rota é a mais barata entre portões, portais (`WarpGate`, os das masmorras e cavernas) e, a partir do mapa de
  agora, a viagem grátis do Atlas para as cidades, quando a pé seria bem mais longe (`GoSearch`: o custo é a distância). É refeita a cada segundo a partir do mapa onde o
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
- Dentro do mapa o caminho é procurado por `Caminho.cpp` (A*), com o próprio teste de movimento do jogo e com a altura: em cima
  e embaixo de uma ponte são lugares diferentes. A busca olha os dois mapas carregados ao mesmo tempo e só termina com o
  personagem pisando no mapa vizinho, fora do antigo. Roda alguns ms por quadro, e ele espera parado: andar às cegas o punha
  em becos e barrancos.
- São três tentativas: passos longos em quadrados de 32 (acha quase tudo, em menos de 1 s), passos de verdade, e quadrados de
  14 para passagens estreitas.
- O caminho achado é andado na memória com os passos do personagem antes de ele sair do lugar. Trecho que falha é fechado e a
  busca recomeça. Degraus altos demais para voltar custam caro: alguns levam a fendas sem saída.
- Na divisa há quase sempre uma soleira que só se passa escorregando de lado; `Cam_Steer` escolhe para onde virar.
- `PtGo_NextField` diz a `FieldMain` (`field.cpp`) qual mapa a viagem precisa, e ele não é trocado no meio do caminho.
- "Ir até" não para na divisa: segue até o ponto de chegada mais perto do mapa de destino.
- Sem caminho por uma passagem, ela fica fechada até o fim daquela viagem e a rota é refeita (`GoShutWay`). Por último usa uma
  vez a viagem grátis para uma cidade; sem ela, desiste (`stuck`). Morrer também para a caminhada.
- Bellatra (30) e a volta da Ancient Weapon (71) ao Secret Laboratory (74) estão em `field.cpp`, mas não têm chão entre elas:
  `GoRelax` as deixa de fora.
- Qualquer clique novo do jogador no jogo para a caminhada (no próprio jogo, venha de onde vier o
  "Ir até": Guia, Maré, Torneio), e a página também chama `PtWeb_GoToStop`.
- Girar a câmera não para a caminhada (setas, Page Up e Down, dedo na tela), e ela fica onde o jogador a deixou até a próxima
  caminhada (`PtCamByHand`). Antes a página parava tudo com uma seta, e o jogo puxava a câmera de volta a cada quadro.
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

## Janela Minhas missões (`PtWeb_Quests`)

`Module._PtWeb_Quests()` põe em `Module.ptQuests` o andamento das missões do próprio jogo e chama
`Module.ptQuestsChanged(o)`: `rank` (`sinChar->ChangeJob`, 0 = 1º rank ... 4 = 5º), `level`, `log`
(`sinQuest_levelLog`: bits 1 = nível 30, 2 = 55, 4 = 70, 8 = 80, 16 = 85, 32 = 90, 64 = 80 extra, 128 = 90 extra)
`active` (pares "código da missão, estado" das missões em andamento, códigos de `sinQuest.h` e `HaQuest.h`),
`count` (por código: `[mortos, pedidos, código do monstro]`) e `novice` (`haElementaryQuestLog`: iniciante e Fury).
A janela é `livro.js` no site; o texto das missões fica nela, escrito a partir dos textos do jogo.
Com o bit 8 de `_PtWeb_PageUi`, a tecla Q e o botão da barra abrem essa janela em vez do quadro do jogo, que só guarda uma missão.

## A walk that gets jammed

`GoTo_Frame` (`AutoHunt.cpp`) measures the place itself: 2.5 seconds within 40 units is a jam. A new path is searched from there; from the second jam on, the spot ahead is avoided (`Cam_Ban`) and the character first steps aside by the turn that leads farthest (`Cam_FreeTurn`). After 8 jams near one place that way out is given up (`GoShutWay`).

`Cam_Steer` turns a little when the next step straight on is refused. Why: on many seams between two floors a character that stops at the wrong hair's breadth can go neither straight on nor sliding.

Monsters and people do not stop the walk: `GoTo_Frame` sets `OverLapPosi`, the game's own state of two characters that already overlap. Why: they are walls for a character, and the search does not know them, so one standing on a narrow way held the whole trip.

## Testing the travel

`tools/viagem` runs the real `AutoHunt.cpp` and `Caminho.cpp` over the real maps in node, without a screen: every passage between two maps, random long trips, and the comparison of `Caminho.cpp`'s fast movement test with the game's own. See its README.
