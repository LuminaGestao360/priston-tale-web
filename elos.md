# Elos

O golpe que dois do grupo fazem juntos. Cada par de classes tem o seu: são 66, e o jogador precisa descobrir.

- **Como nasce:** dois do mesmo grupo acertam o mesmo **chefe** com uma skill, com até 3 segundos entre um e outro. Golpe comum não conta. Não vale no castelo, no Hardcore nem em jogador.
- **O que faz:** junta a metade das duas classes por 8 segundos, para o grupo que está perto, e enche a barra de Quebra em 4 pontos. Duas pessoas da mesma classe: a mesma metade, 1,5 vez.
- **Espera:** 5 segundos entre dois Elos no mesmo chefe, 20 para o mesmo Elo voltar. Se dois pares podem, vem primeiro o que alguém ainda não conhece.
- **Livro dos Elos:** um por personagem. Quem está perto do golpe também aprende. Cada descoberta dá 5 Lembranças, uma vez por conta.
- **O primeiro do mundo:** o par que faz um Elo antes de todos fica com o nome no livro de todo mundo, para sempre, e o servidor inteiro é avisado. GM não conta.
- **Títulos:** Primeiro Elo (ser o primeiro do mundo em um), Boa Companhia (10), Tecedor de Elos (25), Mestre dos Elos (45), Elo Eterno (66).

| Classe | A metade dela |
|---|---|
| Lutador | o chefe recebe 3% a mais de todos |
| Mecânico | escudo de 4% da vida |
| Arqueira | 4% a mais de crítico no chefe |
| Pikeman | mais 6 pontos na barra de Quebra |
| Atalanta | 5% de velocidade de ataque |
| Cavaleiro | o grupo recebe 8% a menos |
| Mago | os Dons voltam 5 segundos antes |
| Sacerdotisa | cura 5% da vida |
| Assassina | 8% a mais no chefe com menos de um quinto da vida |
| Xamã | devolve 6% da mana |
| Artista Marcial | a barra de Quebra enche 25% mais rápido |

Um Elo nunca toma o lugar de um Dom mais forte que já está ligado. Os números são uma proposta: a força toda muda em uma linha (`forca`) do `Elos.txt`.

## Onde está
- `SrcServer/Elos.cpp` (servidor; as linhas para a página estão no começo), `EloConta.h` (contas), `dist/server/Elos.txt` (números, relidos a cada 5 minutos; `ligada 0` desliga).
- O golpe chega por `Classes_Skill` e `Classes_Area` (`Classes.cpp`), que também aplica o efeito em `Classes_Elo`. Por isso os Elos dependem de `Classes.txt` ligado.
- Nomes e força de cada classe: `tools/elos/gerar.py <pasta do site>` escreve `ElosTabela.h` e a parte marcada de `elos.js`. O número de um Elo (307 = Arqueira e Mago) fica gravado nos livros: não muda.
- Arquivos: `DataServer\Elos\<nn>\<personagem>.txt` e `DataServer\Elos\primeiros.txt`.
- Teste das contas: `tools/elos/teste.cpp`. Marca no `server.exe`: `ELOS-1`.

O relógio do servidor passa de 2^31 em máquina ligada há dias. Comparar horas por subtração faz um lugar vazio (hora 0) parecer o mais novo, e nenhum Elo nascia: use `Elo_Older`.
