# Modo foto e visão de longe

O modo foto deixa o jogador girar a câmera em volta do próprio personagem, escolher uma pose, parar a
cena e salvar a imagem. Foi feito para o evento mensal de fotos. Este repositório desenha a cena; os
botões, os filtros, o recorte e o arquivo salvo são da página (`src/game-page-site/foto.js`, no
repositório do site).

## Onde está

- `[project]/src/PhotoMode.h`: tudo do jogo, incluído por `Winmain.cpp`. As funções que a página chama
  (`PtWeb_Photo`, `PtWeb_PhotoCam`, `PtWeb_PhotoAim`, `PtWeb_PhotoLook`, `PtWeb_PhotoFreeze`, `PtWeb_PhotoHero`,
  `PtWeb_PhotoPoses`, `PtWeb_PhotoFace`) estão explicadas no começo do arquivo.
- `Winmain.cpp`: `PtPhoto_Apply` logo depois do movimento suave, `PtPhoto_Camera` antes de montar a
  câmera, e, com o modo ligado, nada da interface do jogo é desenhado.
- Avisos para a página: `Module.ptPhotoEnded(motivo)` (1 perigo ou morte, 2 saiu do mundo) e
  `Module.ptPhotoFrame()`, chamado logo depois de cada imagem. Só dentro dele a página consegue ler a
  tela, porque o navegador limpa a imagem depois de mostrá-la.

## Regras que não podem mudar

- **Só na imagem de quem tira.** Posição, ângulo, pose, luz do dia e quem aparece são trocados antes de
  desenhar e devolvidos logo depois (`PtPhotoGuard`). O servidor, a luta e os outros jogadores não veem
  nada, e o personagem continua onde estava, podendo ser atacado.
- **Não é vantagem.** A câmera fica a no máximo 900 unidades do personagem (`PHOTO_DIST_MAX`). Com a
  vida abaixo de um terço, ou se o personagem morrer, o modo fecha sozinho.
- **A vida vem de `sinGetLife()`.** `lpCurPlayer->smCharInfo.Life[0]` não é a vida do próprio
  personagem: com ela o modo fechava no mesmo instante em que abria.
- **O zoom não desce de 1.** Abaixo disso o recorte do jogo deixa uma borda preta em volta da imagem.

## Visão de longe (`SetRendSight`)

Do alto do Bless Castle só se via neblina e montanha: o cenário depois de 38 células (o padrão) não é
desenhado. Além disso, o jogo não usava toda a distância pedida nas Configurações: quem escolhia 64
células via cerca de 44. Agora a distância escolhida é usada inteira. No castelo, 56 células já mostram
as primeiras torres e 80 mostram a muralha toda.

O peso, medido no castelo com a câmera longe (tempo do processador por imagem, em um computador de teste
sem placa de vídeo, então vale a comparação e não o número):

| Distância | Tempo |
|---|---|
| 24 | 4,7 ms |
| 38 | 4,2 ms |
| 56 | 8,2 ms |
| 80 | 9,4 ms |

Quem escolhe a distância de cada computador são os níveis de gráfico da página (`desempenho.js` e
`mobile.js`, no site).
