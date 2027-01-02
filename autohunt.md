# Auto caça (auto up)

O personagem caça sozinho: ataca o monstro vivo mais perto, usa a skill do botão direito
(se houver uma e a opção estiver ligada) e toma poção (do cinto e, sem ela, da mochila: `cinto.md`) quando a vida
ou a mana caem abaixo do limite. Nunca ataca dentro da cidade e desliga sozinho quando o
personagem morre. Qualquer clique do jogador continua valendo: a auto caça só escolhe um
alvo quando o personagem está parado, sem alvo.

Código: `[project]/src/AutoHunt.cpp` e `AutoHunt.h`. É chamado uma vez por quadro em
`PlayPat3D` (`playmain.cpp`) e o comando de chat é lido em `SendChatMessageToServer`
(`netplay.cpp`). Só o cliente muda; o `server.exe` não precisa ser atualizado.

## Prioridades (a cada quadro, quando está livre)

1. Monstro perto do personagem (até 160) que está batendo nele: luta com ele primeiro. Quem foi
   visto batendo fica lembrado por 4 s, porque o golpe aparece só por um instante. Se algum bate
   enquanto a caça vai pegar um item ou corre para outro monstro, ela larga e revida primeiro;
   o item fica para depois.
2. Coleta: só com a vida acima do limite da poção (luta e bebe primeiro), dentro do raio.
3. O monstro vivo mais perto.
4. Nenhum no raio por 1,5 s (`SeekNext`): vai até o mais perto que o jogo conhece (até 2048); se não há, pergunta ao
   servidor `/onde_cacar` (`#PTDAILY|ONDE|mapa|x|z`) e anda até lá; se nem isso, volta aos lugares onde os últimos
   morreram. Usa a caminhada do Guia com a caça ligada (`GoSeek`), sem avisar a página, e para assim que aparece um
   alvo ou alguém bate nele. Com "Ficar perto de onde liguei", só volta ao ponto de partida.

Depois de matar, com outro monstro a até 350 (`AH_DROP_NEAR`) ela segue para ele e volta para o drop em seguida. Sem nenhum
perto, espera até 2,5 s no lugar (o servidor só põe os itens no chão quando a animação de morte termina). Antes esperava
sempre, e no meio de muitos monstros perdia uns 2 s por morte. Ela guarda onde os
últimos monstros morreram por 30 s e volta para pegar os itens perto desses lugares mesmo além
do raio (até o dobro).

Monstro ou item atrás de um muro: depois de 2,5 s sem avanço, ela dá a volta uma vez (`SeekAround`).
Se a caça ficar 8 s num monstro sem tirar vida dele (em cima de pilar, atrás de muro, de outro
jogador), ela ignora esse monstro por 20 s. Item que não é pego em 6 s (bolsa cheia, preso)
fica ignorado por 60 s.

## O jogador no controle (pausa ao clicar)

Qualquer clique do jogador no jogo (andar, falar com NPC, atacar outro alvo) pausa a caça: ela
solta o alvo e não segura o ataque do clique. Volta sozinha quando o personagem fica parado, sem
cliques, por `AutoHunt.PauseMs` (1,5 s; 1 a 5 s na janela), e passa a caçar em volta do novo lugar.
`Module.ptAutoHuntPaused` e `Module.ptAutoHuntChanged(on, paused)` avisam a página.

## Opções da janela (site `autohunt.js`)

`Module._PtWeb_AutoHuntOpt(id, valor)`, ids `AH_OPT_*` em `AutoHunt.h`: 1 pausa (ms), 2 poção de
estamina (%), 3 mana mínima para a skill (%), 4 ficar perto de onde ligou (distância, 0 = livre),
5 desligar sem poção de vida, 6 não pegar monstro com outro jogador do lado (grupo não conta),
7 atacar primeiro quem está batendo, 8 monstros para usar área, 9 vida para a cura, 10 combo em sequência. `_PtWeb_AutoHuntState` também manda `paused`, `doing` (o que está
fazendo, `Doing`) e `name` (o personagem), e a página guarda as opções por personagem.

## O resumo e a volta depois da morte

`_PtWeb_AutoHuntState` manda também o que a caça de agora (ou a última) rendeu: `secs`, `kills`, `exp`, `gold`, `left` (EXP para
o próximo nível), `potions`, `potMana` e `potStam` (poções de vida, mana e vigor no cinto e nas duas mochilas), `full` (1 algo ficou no chão por falta de lugar, 2 peso
demais, e ele só anda). Ao morrer caçando, ou na viagem, o lugar fica guardado: `died` (mapa, -1 nenhum), `dead`, `diedHunt`.
`_PtWeb_AutoHuntBack(1)` volta para lá e caça; `(0)` esquece. A página pergunta, e nunca volta sozinha.

Entrar no mundo com um personagem desliga a caça e a viagem (`AutoHunt_Enter`, chamado em `SetGameMode`): antes a de um
personagem continuava no outro. Item no chão não tem número próprio e o lugar dele na memória é reusado: `LootSerial` junta o
código e a posição.

## Habilidades escolhidas (site `autohunt.js`, aba Habilidades)

O jogador escolhe quais habilidades a caça usa, separadas em buffs, área e alvo único
(`dwAhAreaTarget`, `dwAhAreaSelf` e a lista de buffs em `AutoHunt.cpp`). Os buffs são renovados quando
acabam. As de ataque seguem a ordem do jogador (`NextAttack`): **em sequência** (opção 10) a próxima é a que vem depois da
última usada, e a que está carregando é pulada; **por prioridade** é sempre a primeira pronta. Uma de área só entra na
vez com monstros bastantes em volta (opção 8, 1 = sempre). As passivas vão na lista com `kind` 5, só para mostrar. Dois
buffs que se cancelam não ficam ligados juntos: escolher um solta o outro. A escolha fica guardada
por personagem. **Uma habilidade nova precisa entrar na lista certa**, senão conta como alvo único.
`SKILL_CYCLONE_STRIKE` é de área em volta do alvo, não do personagem: o caso dela em `OpenPlaySkill`
está comentado no jogo.

## Página escondida (desempenho)

Com a aba escondida ou minimizada o jogo continua rodando (auto caça, chat, conexão) mas não desenha
nada (`PlayD3D`, `PtWeb_PageHidden`), e acorda 20 vezes por segundo por um worker em vez de um timer
(o navegador segura os timers de abas escondidas e o jogo rodava em rajadas, travando o PC e o som).
O som para enquanto a aba está escondida (opção "Sound in background" em `settings.js`). O limite de
quadros (`Module.ptFpsCap`: 30, 60 padrão, 0 = monitor) vale no `PtWeb_WaitFrame`; sem foco, 30.

## Comandos no chat

| Comando | O que faz |
|---|---|
| `/auto` | liga ou desliga |
| `/auto on` / `/auto off` | liga / desliga |
| `/auto vida 50` | toma poção de vida abaixo de 50% (0 = nunca) |
| `/auto mana 30` | toma poção de mana abaixo de 30% (0 = nunca) |
| `/auto raio 640` | distância máxima para procurar monstros (64 = uma célula do mapa; 128 a 2048) |
| `/auto skill on` / `off` | usa a skill do botão direito / só ataque normal |
| `/auto coleta ouro` / `tudo` / `off` | pega só ouro (padrão) / ouro e itens / nada do chão |

## O que o personagem pega

- `AutoHunt.LootMask`: um bit por tipo (`LOOT_` em `sinPetBonus.h`), o mesmo número do pet. A página manda com `_PtWeb_AutoHuntOpt(11, N)` (aba "O que pegar").
- `AutoHunt.Hands` (opção 12, ligada): o que cair até 170 passos dele, e estiver marcado, ele pega sem clique, com a caça ligada ou não (`HandsTick`, `Pet.cpp`). Antes a escolha só valia com a auto-caça ligada, e parecia não funcionar.
- O que o pet vai buscar fica para o pet. O que o jogador jogou fora ninguém pega de volta (`PtLoot_WasThrown`), e o que não cabe na bolsa fica no chão.

## Na página

- `Module._PtWeb_AutoHunt(n)`: 1 liga, 0 desliga, -1 alterna (para botões da página).
- `Module.ptAutoHunt` diz se está ligada, e `Module.ptAutoHuntChanged(on)`, se a página
  definir essa função, é chamada a cada mudança.

## Botões do celular (site `mobile.js`)

- `Module._PtWeb_Attack(botao, raio)`: vai no monstro vivo mais perto dentro do raio, como se o
  jogador tivesse clicado nele, com o ataque normal (1) ou a skill do botão direito (2), e
  continua até ele cair. Devolve 0 (nada perto), 1 (alvo escolhido) ou 2 (já está lutando com
  esse botão: nada muda, então a página pode chamar de novo enquanto o botão está apertado).
  Usa a mesma escolha de alvo da auto caça (primeiro quem está batendo no personagem), sem
  ligar a auto caça e sem mensagens no chat.
  **No PVP** ele também mira em jogadores, mas só em quem o servidor deixa atacar naquele momento
  (`PkMode_CharState`): o adversário do Duelo e da Arena depois do preparo; na Zona de Guerra, no Torneio e no
  Castelo, todos menos o grupo e o clã. A ordem é: o rival dos últimos golpes (dele ou seus, por 5 segundos),
  mesmo no meio de um monstro; depois um rival ao lado; senão o mais perto, rival ou monstro (entre os monstros, primeiro quem está
  batendo). Quem usou Vanish não é achado. Fora do PVP nada muda, e a auto caça nunca ataca jogador.
- `Module._PtWeb_Belt()`: escreve em `Module.ptBelt` o que há nos 3 espaços de poção do cinto,
  `[tipo, quantidade] x3` (tipo 1 vida, 2 mana, 3 estamina, 0 vazio), para os botões de poção.

## The mouse still for 3 minutes

The game drops every blow when the mouse has not moved for 3 minutes (`dm_SendTransDamage`, `Damage.cpp`, an old guard against bots). The auto hunt therefore counts as the player being there: `AutoHunt_Frame` renews `dwLastMouseMoveTime`. Before 2026-12-22 a hunt left alone went on swinging without taking any life. The same guard also counted 3 minutes without walking; that part is gone, because a long fight with a boss lost all its damage. `PtWeb_Attack` renews it too: a phone player who only used the buttons for 3 minutes was hitting for nothing.
