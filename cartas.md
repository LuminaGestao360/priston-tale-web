# Cartas do Dragão

O dragãozinho que recebe todo personagem novo anda com ele desde o nível 1 (`pets.md`) e também escreve: 25 cartas, do nível 1 ao 145, cada uma apresenta **uma** mecânica no nível em que ela começa a fazer sentido. O jogador faz a coisa uma vez, a carta fica cumprida e paga um apoio pequeno mais EXP de aventura.

**Por que:** o jogo tinha todas as mecânicas (contratos, masmorras, Ordens, Caçadas, Maré, Asas, títulos, aging...), mas nada as apresentava. O menu mostrava tudo de uma vez no nível 1, e o jogador ficava só caçando.

## Regras
- Uma carta "do momento" por vez: a última que chegou, entre as ainda abertas. Quando cada uma chega é com a fila (`novidades.md`): uma por vez, com 10 minutos de jogo entre elas. "Deixar para depois" guarda a carta e mostra a seguinte; dá para voltar a ela.
- Fazer a coisa antes da hora vale: a carta fica devida e paga quando o nível chega. Nada obriga ninguém a seguir a ordem.
- Personagem que já existia: as cartas de mais de 10 níveis abaixo dele nascem guardadas ("Para depois"), sem avisos. As que ele já cumpriu por ser quem é (classe, clã, Ordem) são pagas na primeira entrada.
- Prêmio é só apoio (poções, horas de EXP, Lembranças) e vai para o Distribuidor de Itens. Nada de força nem item de combate.
- O dragão não vai mais embora: no nível 10 ele pergunta se pode ficar. A palavra `DRAGAO` nos prêmios (mascote antigo por 1 dia) continua existindo, mas nenhuma carta a usa.

## Onde está
- Servidor: `SrcServer/Cartas.cpp`, textos e prêmios em `dist/server/Cartas.txt` (o formato está no topo do arquivo; o servidor relê quando o arquivo muda). Progresso por personagem em `DataServer/Cartas/`.
- Os gatilhos chamam `Cartas_On( jogador , "gatilho" , numero )` de dentro de cada mecânica (Jornada, Daily, Cacadas, Contratos, Oferenda, Ordem, Titulo, Asas, Masmorras, Torneio, OnSever). Para apresentar uma mecânica nova: uma chamada dessas e uma linha no `Cartas.txt`.
- Não mude o número (ID) de uma carta que já está no ar: ele é a chave do progresso.
- Página: `cartas.js` no site (carta do momento no Guia, aviso e janela). Sem o `cartas.js` nada muda no jogo; com o site novo e o servidor antigo, nada aparece.
- Falas do dragão do nível 1 ao 10: `data/image/Sinimage/PetData/PetMessage.txt` (cp1252, em português; linhas de até uns 65 caracteres, para não passarem por baixo do Guia). Mudou o arquivo, mude a linha dele em `data_manifest.txt` (tamanho e BLAKE2b de 8 bytes).
- Marca no `server.exe`: `CARTAS-1`.
