# Segredos

Coisas para descobrir: o Livro dos Segredos, o segredo do casal, o Enigma do Mês, as criaturas raras e os mercadores escondidos. Prêmio é título e história: **nunca** EXP, ouro nem item forte (regra do dono). A única exceção, pedida por ele, é um item leve da Loja por conta por dia na criatura rara.

**As respostas não ficam aqui.** O repositório é público e os arquivos do jogo também: o `Segredos.txt` de verdade existe só na VPS, ao lado do `server.exe`. Aqui fica o `Segredos.exemplo.txt`, com cada linha explicada. A página recebe só a pista; título, palavra e história vão apenas para quem já achou. Sem o `Segredos.txt`, tudo fica desligado.

- **Livro**: falar no chat aberto a palavra certa no mapa certo (alguns só à noite do jogo, das 23h às 4h, uns 4 minutos a cada 19). Acento, maiúscula e pontuação não importam, e a palavra pode estar no meio da frase. Quem fala só a palavra no lugar errado ou na hora errada recebe um aviso. A resposta certa não aparece para quem está perto. O primeiro nome fica para sempre; GM pode testar e nunca vira o primeiro.
- **Casal**: os dois casados, juntos no lugar e na hora, por 8 segundos. Só eles veem a cena. A página do casal não conta para os títulos de 5 e 10.
- **Enigma do Mês**: quatro versos, nos dias 1, 8, 15 e 22. Várias contas dizem a palavra no lugar dentro de poucos minutos. Mês sem linha `enigma` = sem enigma.
- **Criaturas raras**: chegam sem aviso, num mapa da lista onde haja jogador. Cada golpe tira de 2% a 5% da vida, de quem quer que seja, para o iniciante também conseguir. O Velho Morif nasce pequeno e cresce a cada golpe: é o programa do jogo que faz isso com o som MORIF no nível 60 (`character.cpp`), por isso não mude o nível dele.
- **Mercadores**: um lugar por dia para cada um, igual o dia todo mesmo se o servidor reiniciar, sempre num ponto onde nasce monstro. Só vendem item com preço em ouro no `OpenItem` e que não está na Loja.

## Onde fica

- `[project]/src/SrcServer/Segredos.cpp`: regras, dados e as linhas `#PTDAILY|SEG|...` (lista no começo do arquivo). `Casamento_Spouse` (Casamento.cpp) diz quem é o par; `Titulo.cpp` junta os títulos; `Cacadas_Damage` passa pelo limite de golpe.
- `tools/segredos/gerar.py`: gera os monstros `RARO_*.inf`, os `segredo-*.npc`, o Hopy dourado (`char/monster/hopz`) e, no site, `src/lib/segredos-manifest.ts`.
- Dados: `DataServer\Segredos`.
- Janela e cena: `segredos.js`, no site.

GM: `/segredos_gm reler`, `/segredos_gm raro N` (no mapa onde está), `/segredos_gm mercadores` (onde estão hoje).

## Atualizar a VPS

Publicar o site antes (senão o Hopy dourado fica invisível). Os arquivos vão com o `tools/cidades/atualizar.sh` (lista em `tools/cidades/arquivos.txt`), no mesmo reinício das outras frentes; o `Segredos.txt` e as duas linhas `RARO_*.inf` do `MonsterLoad.txt` vão à parte, antes dele.
