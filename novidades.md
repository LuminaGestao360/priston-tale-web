# Fila de novidades e registro

## A fila
Uma novidade por vez. Cada Carta do Dragão (`cartas.md`) apresenta uma parte do jogo; a fila (`SrcServer/Novidades.cpp`) diz **quando** ela chega:
- o nível da carta já foi alcançado;
- passaram 5 minutos de jogo desde a anterior até o nível 60, e 10 depois dele (ficar parado 5 minutos não conta). Eram 10 para todos: quem subia rápido recebia no nível 40 a carta do 21;
- não está lutando (3 segundos sem bater). Quem nunca para, como na auto-caça, espera no máximo mais 5 minutos.

Quem sobe rápido não perde nada: recebe tudo na ordem. O teste de classe (`frente` no `Cartas.txt`) passa na frente, porque sem ele o personagem trava.

Quem já jogava quando a fila chegou não é mandado de volta: tudo abaixo do nível dele já nasce apresentado.

## As portas do Menu
`portas ID nome,nome` no `Cartas.txt` diz que botões do Menu aparecem quando a carta chega. No nível 1 são quatro: Jornada, Auto-caça, Grupo e Modo foto. A página recebe a lista em `#PTDAILY|NOV|S|` e a novidade em `#PTDAILY|NOV|E|`. GM vê todas. Site novo com servidor antigo: aparecem todas.

A porta é só o botão: nada no servidor é proibido antes dela, e os atalhos do teclado continuam.

## O registro
`DataServer/Registro/AAAA-MM.csv`: quando o personagem começou, cada dia em que entrou, cada nível com os minutos jogados, cada novidade, e em que mapa saiu. O resumo, na VPS:

    bash /root/fundacao.sh relatorio

Mostra quantos chegam ao 5, 10, 20, 40, 60 e 100 e em quanto tempo, quantos voltam no dia e na semana seguinte, e em que nível, mapa e novidade pararam os que não voltam. (`relatorio 30`: só quem começou nos últimos 30 dias.)

## Testes
- `tools/novidades/teste.cpp`: joga um personagem rápido até o 40 com as cartas de verdade e confere que nunca vêm duas juntas.
- Marca no `server.exe`: `#PTDAILY|NOV|S|`.
