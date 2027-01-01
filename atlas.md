# Atlas: a janela do Teleport Core

O item Teleport Core (BI108, o azul) abre no navegador o Atlas do site (`src/game-page-site/atlas.js` no eternalpriston) no lugar das 7 páginas
de lista. O mesmo Atlas abre pelo Menu, sem o item. O `server.exe` só conta as viagens do dia.

- **Destinos**: `TelePort_FieldNum` (`sinbaram/HaPremiumItem.cpp`), 64. Os de número 70 a 75 são só do Atlas: Ricarten, Pillai, Navisko,
  Floresta de Bambu, Terra do Crepúsculo e Vila Ruinen. As páginas antigas não os mostram. Mapa novo: uma linha aqui e uma em `atlas.js`.
- **Cidades**: a viagem é grátis, com ou sem o item (Ricarten, Pillai, Navisko e Eura, esta do nível 90 em diante; a lista é `PtAtlas_Town`). Não vale 5 segundos depois de perder vida, nem
  de um lugar fora da tabela (castelo, Bellatra, arenas, masmorras de Laxe), para não virar fuga.
- **Mapas de caça**: gastam 1 Teleport Core, com o nível mínimo da tabela, pelo mesmo caminho de antes (`UseTeleportScrollItem`).

| Função (`AutoHunt.cpp`) | O que faz |
| --- | --- |
| `_PtWeb_AtlasOn(1)` | A página tem a janela: o item chama `Module.ptAtlasOpen()`. Sem isso abre a janela antiga |
| `_PtWeb_Atlas()` | `Module.ptAtlas` = `{level, cores, rows: [{field, level, town, why}]}`; -1 fora do mundo |
| `_PtWeb_AtlasGo(mapa)` | Viaja no passo seguinte do jogo. 0, ou o motivo |

Motivos (`why`): 1 nível, 2 sem Core, 3 o Core está na outra metade da bolsa, 4 outra janela aberta, 5 em luta, 6 daqui não dá, 7 já está lá, 8 acabaram as viagens grátis do dia.

## Limite por dia e o Passe (VIP)
O servidor conta por conta (`SrcServer/Atlas.cpp`, `DataServer\Atlas`), à meia-noite zera, e os números ficam em `Atlas.txt`, lido na hora:

| | Sem o Passe | Com o Passe |
| --- | --- | --- |
| Viagem grátis para cidade | 10 por dia | sem limite |
| Mapa de caça sem gastar o Core | não tem | 5 por dia |
| Mapa de caça com 1 Core | sem limite | sem limite |

Até o nível 20 ninguém tem limite de cidade. A viagem que o Guia usa no caminho também conta. Quem está num lugar sem saída a pé pode sair mesmo
sem viagem. A página pergunta (`/atlas_estado`), avisa cada viagem (`/atlas_cidade`, `/atlas_caca`) e passa a resposta ao jogo com
`_PtWeb_AtlasLeft(cidades, cacas)`; o jogo chama `Module.ptAtlasTrip(cidade 0/1)` a cada viagem contada. Sem resposta do servidor não há limite.
Quem viaja é o navegador, então o limite vale para quem joga normalmente, não é barreira contra programa alterado.

Na VPS: `tools/atlas/atualizar.sh`.

## Core no meio da luta
- Quem viaja por core sai da luta antes: `PtLeaveFight` (`playmain.cpp`) larga o alvo, o golpe, o próximo golpe e os botões apertados. Vale para o core azul, o de Éter e o de clã.
- O core de Éter sai da bolsa na hora e a viagem vem no fim do movimento. Um atordoamento no meio apagava esse movimento: o core sumia, ninguém viajava, e a próxima poção virava a viagem. `EtherCore_Frame` (`playsub.cpp`) pede o movimento de novo até ele sair. Quem morre antes fica. Um segundo core durante o primeiro fica na bolsa.
- O programa só pode ter uma espera por vez (Asyncify). Uma chamada da página (`_PtWeb_*`) que também esperava tomava o lugar da espera do jogo, e a tela parava de vez. `PtPerf_InPageCall` (`ptplatform/ptperf.h`): dentro dela ninguém espera.
