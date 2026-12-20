# Guia da Jornada: "Ir até" e "Ir e caçar"

O personagem anda sozinho até outro mapa, passando pelos portões entre mapas (os pontos de
`FieldGate` em `field.cpp`, onde andar adiante carrega o mapa vizinho), como um jogador segurando o
mouse. Só o cliente muda (`game.wasm`); o `server.exe` não precisa ser atualizado.

Código: fim de `[project]/src/AutoHunt.cpp` (`GoTo_Frame`, chamado no começo de `AutoHunt_Frame`).

- A rota é uma busca em largura pelos portões, refeita a cada segundo a partir do mapa onde o
  personagem está. Anda até o portão do próximo mapa; ao entrar no mapa de destino para e, em
  "Ir e caçar", liga a auto caça (nunca em cidade).
- Mapas que só se alcançam por portal ou teleporte (masmorras) não têm rota a pé: a página avisa.
- Sem avanço por 4 s ele dá um passo para o lado (esquerda, direita, cada vez um pouco mais);
  depois de 5 tentativas desiste (`stuck`). Morrer também para a caminhada.
- Qualquer clique ou tecla do jogador para a caminhada (a página chama `PtWeb_GoToStop`).

Funções para a página (site `guia.js`):

| Função | O que faz |
| --- | --- |
| `PtWeb_GoToField(campo, caçar)` | Anda até `sField[campo]`. Devolve quantos mapas faltam, 0 se já está lá, -1 sem rota a pé |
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
