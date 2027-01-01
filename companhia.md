# Companhia

Bento e Serena, dois aventureiros que a Maré fez o mundo esquecer, caçam com quem está começando. Não são jogadores, e o nome diz isso: "Bento (Companhia)".

- **Bento, defensor:** chama para si até 3 monstros que atacam o jogador ou a Serena. Chefe ele não segura. Vida: 150% da do dono. Dano: 25% do golpe do dono.
- **Serena, curandeira:** cura 6% da vida de quem está abaixo de 75%, uma vez a cada 6 segundos: primeiro o dono, depois o Bento, por último ela. Dano: 10%.
- **Até o nível 40.** No 41 eles se despedem e vão embora. A Serena lembra o jogador de procurar um clã, que a carta do nível 26 já apresentou.
- **Em grupo:** cada jogador que entra toma o lugar de um. Com dois jogadores, o líder fica com a Serena, ou com o Bento se o outro é Sacerdotisa. Com três, nenhum. Quem não é líder não traz os seus, senão seis pessoas trariam doze.
- **Nunca começam uma luta.** Batem em quem o dono está atacando, ou em quem atacou um dos três.
- **EXP, ouro e itens são do dono**, como nas criaturas dos cristais.
- **Não entram** na cidade, no castelo, no SOD, na arena, em duelo nem no Desafio das Masmorras. Voltam sozinhos quando o jogador sai de lá.
- **Quem cai volta em 60 segundos.** Com o dono parado por 10 minutos, os dois descansam até ele andar.

Todos os números estão em `Companhia.txt`, relido a cada 5 minutos: `ligada 0` manda os dois embora sem reiniciar.

## Onde está
- `SrcServer/Companhia.cpp` (servidor; a linha para a página está no começo) e `CompanhiaConta.h` (contas).
- São criados como as criaturas dos cristais (`lpMasterPlayInfo`, `Brood` `smCHAR_MONSTER_USER`), com os corpos "Fallen Knight" e "Fallen Priestess" do Templo dos Caídos no tamanho de um jogador (`wPlayClass[1]`; as fichas têm a metade). O jogo já sabe seguir o dono, mostrar nome e vida e dar a morte a ele, por isso o programa do navegador não muda.
- `srAutoCharMain` (`OnSever.cpp`) pergunta a `Companhia_Target` em quem eles batem. As skills de área do dono não os acertam (`Svr_Damge.cpp`).
- A vida do jogador fica no jogo dele: a cura vai pela mesma mensagem da Sacerdotisa (`smTRANSCODE_HEALING`).
- Página: `companhia.js` no site. Comandos: `/companhia_dados`, `/companhia N 0|1` (1 Bento, 2 Serena, 3 os dois).
- Arquivos: `DataServer\Companhia\<nn>\<personagem>.txt`, só quem o jogador chamou.
- Teste das contas: `tools/companhia/teste.cpp`. Na VPS: `tools/companhia/atualizar.sh`. Marca no `server.exe`: `COMPANHIA-1`.
