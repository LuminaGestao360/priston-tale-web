# A Maré do Esquecimento (evento diário)

Servidor (SrcServer/Mare.cpp), arquivo `Mare.txt` ao lado do server.exe (lido a cada 5 minutos).
- Todo dia, no horário (padrão 20h, 30 min), a Maré sobe em 3 mapas do dia (1 de nível iniciante, 1 médio, 1 avançado; muda todo dia). Monstros mortos ali dão +30% EXP, +30% drops e +20% ouro. Soma com os eventos fixos e com a Third Eyes.
- Avisos para o servidor todo: 10 min antes, ao começar e ao terminar.
- Linhas para a página: `#PTDAILY|M|S|estado|minutos|exp|drop|ouro` (0 nada, 1 sobe em breve, 2 ligada) e `M|P|nivel|campo|nome`.
- Site: mare.js (faixa no topo quando a Maré está perto/ligada, com "Ir e caçar").
