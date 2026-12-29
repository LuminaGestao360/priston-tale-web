# Especialidade dos mapas

Cada mapa de caça solta um pouco mais de um tipo de item, sem tirar nada do que já solta. Só o servidor muda.

- A tabela é o arquivo `MapDrops.txt` na pasta do server.exe. Linha: `PARTE-DO-NOME-DO-MAPA ITEM CHANCE`. A chance é de 10000 por monstro (300 = 3%, máximo 2000). O item é o nome do arquivo em `GameServer\OpenItem` (OS101 = Lucidy, PL101 = Mini Life Potion, FO110 = Mi Force, BI111 = Copper Ore).
- O servidor lê o arquivo de novo a cada 5 minutos: dá para ajustar sem reiniciar. Sem o arquivo, nada muda.
- O item cai no chão, onde o monstro morreu, como qualquer drop. Invocações e monstros sem mapa não contam.
- O nome vale por pedaço: `fore-1` sozinho também pegaria o `o_fore-1` do Novo Jogo+. Por isso as linhas começam com a barra (`\fore-1`).
- O `dist/server/MapDrops.txt` cobre todos os mapas de caça por tipo (floresta, ruína, deserto/masmorra, minas, gelo, ilhas, terras de chefe). Os valores são conservadores; ajuste olhando a economia.

Código: `SrcServer/MapDrops.cpp` (`MapDrops_Roll`) e `rsMapDrop_Put` em `OnSever.cpp`, chamado onde o abate é creditado.
