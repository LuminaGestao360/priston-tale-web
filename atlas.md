# Atlas: a janela do Teleport Core

O item Teleport Core (BI108, o azul) abre no navegador o Atlas do site (`src/game-page-site/atlas.js` no eternalpriston) no lugar das 7 páginas
de lista. O mesmo Atlas abre pelo Menu, sem o item. Só o programa do jogo muda; o `server.exe` não.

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

Motivos (`why`): 1 nível, 2 sem Core, 3 o Core está na outra metade da bolsa, 4 outra janela aberta, 5 em luta, 6 daqui não dá, 7 já está lá.
