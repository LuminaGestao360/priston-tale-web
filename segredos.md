# Segredos

Coisas para descobrir: o Livro dos Segredos, o segredo do casal, o Enigma do Mês, as criaturas raras e os mercadores escondidos. Prêmio é título e história: **nunca** EXP, ouro nem item forte (regra do dono). A única exceção, pedida por ele, é um item leve da Loja por conta por dia na criatura rara.

**As respostas não ficam aqui.** O repositório é público e os arquivos do jogo também: o `Segredos.txt` de verdade existe só na VPS, ao lado do `server.exe`, com o `Segredos-extra.txt` (mesmo formato, lido depois; serve para juntar páginas sem tocar no primeiro). Aqui fica o `Segredos.exemplo.txt`, com cada linha explicada. A página recebe só a pista; título, palavra e história vão apenas para quem já achou. Sem o `Segredos.txt`, tudo fica desligado.

- **Livro**: falar no chat aberto a palavra certa no mapa certo (alguns só à noite do jogo, das 22h às 5h30, 6 minutos a cada 19). Acento, maiúscula e pontuação não importam, e a palavra pode estar no meio da frase. Quem fala só a palavra no lugar errado ou na hora errada recebe um aviso. A resposta certa não aparece para quem está perto. O primeiro nome fica para sempre; GM pode testar e nunca vira o primeiro.
- **O Livro esquenta**: no mapa certo o Livro fica morno, perto do lugar fica quente e no lugar fica em brasa; na hora errada ele "dorme". A página recebe só o calor (`B|`), nunca o lugar.
- **Dizer pela janela**: a caixa do Livro manda `/segredos_dizer`, a mesma regra do chat, e responde se falta lugar, hora ou palavra (`W|`). Uma resposta a cada 2 segundos.
- **Centelhas**: compram pistas a mais de uma página (`/segredos_centelha N`): o mapa, depois a hora e o tamanho das palavras, depois a primeira e a última letra, por 1, 2 e 3 centelhas. Ganha-se 1 por abrir o Livro no dia, 1 por mercador encontrado no dia, 2 por criatura rara no dia e 1 por segredo achado. Guarda no máximo 9. Não se compram nem se trocam.
- **`@parado`** no lugar das palavras: não se diz nada, fica-se parado 12 segundos no lugar. **`depois N | M`**: a página N só abre para quem achou a M.
- **Casal**: os dois casados, juntos no lugar e na hora, por 8 segundos. Só eles veem a cena. A página do casal não conta para os títulos de 5 e 10.
- **Enigma do Mês**: quatro versos, nos dias 1, 8, 15 e 22. Várias contas dizem a palavra no lugar dentro de poucos minutos. Mês sem linha `enigma` = sem enigma.
- **Criaturas raras**: chegam sem aviso, num mapa da lista onde haja jogador. Cada golpe tira de 2% a 5% da vida, de quem quer que seja, para o iniciante também conseguir. Quem estiver no mapa é avisado quando ela chega, e quem acertou 3 golpes ou mais ganha título, centelhas e o item do dia, não só quem deu o último. O Velho Morif nasce pequeno e cresce a cada golpe: é o programa do jogo que faz isso com o som MORIF no nível 60 (`character.cpp`), por isso não mude o nível dele.
- **Mercadores**: um lugar por dia para cada um, igual o dia todo mesmo se o servidor reiniciar, sempre num ponto onde nasce monstro. Só vendem item com preço em ouro no `OpenItem` e que não está na Loja. O Livro mostra quais a pessoa já achou hoje; achar todos dá o título de `titulo_mercadores`.

## Onde fica

- `[project]/src/SrcServer/Segredos.cpp`: regras, dados e as linhas `#PTDAILY|SEG|...` (lista no começo do arquivo). `Casamento_Spouse` (Casamento.cpp) diz quem é o par; `Titulo.cpp` junta os títulos; `Cacadas_Damage` passa pelo limite de golpe.
- `tools/segredos/gerar.py`: gera os monstros `RARO_*.inf`, os `segredo-*.npc`, o Hopy dourado (`char/monster/hopz`) e, no site, `src/lib/segredos-manifest.ts`.
- Dados: `DataServer\Segredos`; centelhas, pistas compradas e criaturas de cada personagem em `luz\`, e as criaturas derrotadas em `raros.txt`.
- Janela e cena: `segredos.js`, no site.

GM: `/segredos_gm reler`, `/segredos_gm raro N` (no mapa onde está), `/segredos_gm mercadores` (onde estão hoje).

## Atualizar a VPS

Publicar o site antes (senão o Hopy dourado fica invisível). Os arquivos vão com o `tools/cidades/atualizar.sh` (lista em `tools/cidades/arquivos.txt`, com os do PVP e o `MonsterLoad.txt`), no mesmo reinício das outras frentes; o `Segredos.txt` e o `Segredos-extra.txt` vão à parte, antes dele. Mudar só esses dois não pede reinício.
