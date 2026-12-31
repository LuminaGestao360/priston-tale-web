# Física do personagem: pessoas, monstros e paredes

O personagem do próprio jogador (só ele) anda por `Passo_Move` (`[project]/src/Passo.cpp`), chamado em `smCHAR::Main` no
lugar de `MoveAngle2`. Os outros continuam vindo do servidor.

## O que o jogo fazia
- **Parede:** só sabia virar 67 graus com metade da velocidade. Ao longo de um muro, um passo ia reto e o outro desviava:
  o personagem tremia.
- **Gente e monstro:** ao encostar, voltava ao lugar de antes. De frente, ficava parado para sempre.
- **Dois já sobrepostos** (nasceram no mesmo ponto, ou um parou em cima do outro) se atravessavam à vontade.

## O que faz agora
- O passo vira só o necessário, de 11 em 11 graus: até 67 numa parede, até 90 em volta de alguém. Nunca anda para trás, e
  um desvio nunca leva a um degrau que não dá para subir de volta.
- Ninguém entra em ninguém: 16 unidades entre dois corpos, a medida que o jogo já usava. Quem já está dentro pode sair.
- Quem para em cima de uma pessoa ou de um NPC dá um passo para fora (`Passo_Stand`).
- **Ninguém fica preso:** 0,5 s empurrando pessoas (`PASSO_STUCK`), ou 1 s monstros (`PASSO_STUCK_MOB`), sem sair do lugar,
  e ele passa por dentro. Sem isso, um grupo parado fecharia uma porta.
- A criatura do cristal e a Companhia do próprio jogador nunca atrapalham o dono.
- Na viagem automática também contorna, em vez de atravessar todo mundo. O caminho segue o desvio antigo nas paredes
  (`nTurns` 3 em `Cam_Test`), porque foi com ele que `Caminho.cpp` o calculou.

## Teste
`tools/passo/passo.cpp` compara o passo antigo e o novo nos mapas de verdade, sem tela. Compilar com
`SIM=$PWD/tools/passo/passo.cpp tools/viagem/build.sh ...` (ver `tools/viagem/README.md`) e rodar
`node tools/passo/passo.mjs 3 2592 -18566 3,21,0,24,11,9,31`. Em 400 caminhadas contra paredes por mapa, os trancos caíram para
cerca de um sétimo.
