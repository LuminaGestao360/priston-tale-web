# A primeira caminhada

O personagem novo sai da cidade a pé. Pedido do dono (2026-12-28): "a primeira caminhada faz parte do jogo". Antes, depois da cena do
dragão, a página o levava direto para o meio dos monstros.

Uma trilha de setas douradas no chão mostra o caminho até o portão e, do outro lado, até os primeiros monstros. Uma luz corre por ela na
direção certa. Só aparecem as próximas 11 setas, a partir de onde ele está: se ele se afasta, a trilha recomeça do ponto mais perto.

| Função (`src/Trilha.h`) | O que faz |
| --- | --- |
| `PtWeb_TrailPoint(i,x,z)` | ponto `i` do caminho, em unidades do mapa; `0` começa um caminho novo; até 256 pontos |
| `PtWeb_TrailLeft()` | quanto falta até o fim; `-1` sem trilha |
| `PtWeb_TrailOff()` | tira a trilha |

- Só no navegador (`Winmain.cpp`, `PtTrail_Draw`, depois do 3D do quadro). São no máximo 11 setas com a borda escura, e nenhuma sem trilha.
- A câmera fixa, a de todo personagem novo, vira sozinha para a trilha subir na tela, e vem atrás dele nas curvas (`PtTrail_Turn`). Sem isso
  a trilha nascia fora da tela. Quem mexe na câmera com o dedo a deixa livre, e ela não vira mais sozinha; pelas teclas, ela espera 8 s.
- Não anda por ele e não manda nada ao servidor. Quem sabe o caminho é a página: `WAYS` em `passos.js` do site, um para cada cidade,
  gravado de um personagem andando. Se o portão ou o lugar de nascer mudar, grave de novo (`PtWeb_GoDebug` dá a posição).
- Dois pontos a mais de 400 de distância contam como portal: nada é desenhado entre eles.
- `PtWeb_FirstTrip` (`AutoHunt.cpp`) continua no programa para páginas antigas. A página nova não o chama.
