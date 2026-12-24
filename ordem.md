# Ordens de classe

Cada classe tem uma Ordem, com um Mestre, uma casa no mundo, dez postos e um Espelho do mês. O texto fica no site
(`ordem-historia.js`); aqui ficam as contas, os prêmios e os lugares. Marca no server.exe: `ORDEM-3`.

| Arquivo | O que faz |
|---|---|
| `SrcServer/Ordem.cpp` | juramento, dez postos, provas, semana, viagem, comandos e as linhas que a janela lê |
| `SrcServer/OrdemCasas.cpp` | Mestres, estátuas e moradores no mundo, Salão das Onze, mês, Espelho e baús |
| `SrcServer/OrdemProva.cpp` | o desafio do Mestre (prova Provar), um por classe |
| `SrcServer/Ordem.h` | o que os três dividem |
| `dist/server/Ordem.txt` | todos os números e lugares, relido a cada 5 minutos |

## As onze casas

Quatro Mestres moram em cidades (Lutador em Ricarten, Atalanta em Pillai, Mecânico em Navisko, Artista Marcial em Eura) e
sete em mapas. Todos dão exatamente a mesma coisa. O servidor abre cada Mestre, a estátua e, nas casas longe da cidade, um
armazém e uma loja, nas linhas `casa`, `estatua` e `morador`. Nenhum `.spc` muda. O ponto de nascimento de monstro a menos de
600 de uma casa fica fechado enquanto o servidor roda (`Ordem_PointsReopen` o devolve antes de gravar o arquivo do mapa).

- **Primeira visita**: a janela mostra o caminho e marca o lugar no mapa. Navisko e Eura têm caravana grátis nessa primeira
  vez, saindo de Ricarten ou de Pillai.
- **Depois dela**: `/ordem_casa` leva de graça e `/ordem_volta` traz de volta à cidade do reino. Não dá para ir morto, do PVP,
  do Sod ou do castelo.
- **Salão das Onze** (mapa 47, a antiga Sede, `/ordem_sede`): as onze estátuas em roda, armazém e loja.

## Os dez postos

O juramento (nível 21) dá o posto 1. Cada posto seguinte sobe na casa do Mestre com **três das cinco provas**.

| Posto | Nível | Caçar | Ajudar | Níveis abaixo | Criar |
|---|---|---|---|---|---|
| 1 Iniciado | 21 | | | | |
| 2 Companheiro | 45 | 200 | 1 | 10 | 3 |
| 3 Veterano | 65 | 500 | 1 | 15 | 5 |
| 4 Guardião | 80 | 800 | 2 | 20 | 6 |
| 5 Mestre da Ordem | 100 | 1000 | 2 | 20 | 8 |
| 6 Arauto | 120 | 1500 | 3 | 20 | 10 |
| 7 Cronista | 140 | 2000 | 3 | 20 | 12 |
| 8 Sábio | 160 | 2500 | 4 | 20 | 15 |
| 9 Lenda | 180 | 3000 | 5 | 20 | 18 |
| 10 Eterno | 200 | 4000 | 6 | 20 | 20 |

- **Caçar**: monstros do mapa da classe (`mapa`).
- **Ajudar**: vencer um Desafio de masmorra ao lado de alguém com os níveis a menos da tabela.
- **Explorar**: chegar aos três marcos do posto (`marco`).
- **Criar**: aprimoramentos e misturas que deram certo.
- **Provar**: o desafio do Mestre, um para cada classe (`provar`).

A força de cada posto (+1% de dano e de vida) é do `Forca.txt`, que lê `Ordem_Rank`. O Dom da classe lê `Ordem_Posto`.
Os prêmios são itens do Distribuidor e Lembranças (`premio_posto`). Capa, pose e traje próprios das Ordens não existem ainda.

## Semana e Espelho do mês

Os pontos vêm das cinco provas, com um teto por tipo e por semana (`tetos`), então só matar monstro não leva ninguém ao topo.
Na segunda-feira a Ordem campeã é anunciada (soma dos seus 10 melhores, para classe cheia não ter vantagem).

No primeiro dia do mês, quem fez mais pontos em cada Ordem vira o **Espelho**: a estátua ganha o corpo e o nome dele, a
entrada dele no jogo é anunciada, e o clique mostra os itens equipados, as asas, o pet e os pontos de habilidade. É honra e
prêmio, sem força. Os dez melhores ganham um baú e quem fez o mínimo ganha Lembranças. Até o primeiro Espelho, a estátua é a
do Mestre.

## Quem já estava em uma Ordem

O posto continua com o mesmo nome: Companheiro é o 2, Veterano é o 3 e Mestre da Ordem é o 5. Quem estava no meio de uma
prova começa a nova com a mesma parte já feita (`Convert`).

## Dados

- `DataServer\Ordem\<hash>\<personagem>.txt`: a linha 1 é a do formato antigo, então o server.exe de antes ainda lê o arquivo;
  a linha 2 (`V3`) tem posto, provas, marcos e visita.
- `DataServer\Ordem\semana.txt`, `campea.txt`, `mes.txt`, `espelho.txt` e `bau.txt` (baús de quem estava fora do jogo).

## NPCs

- **Mestre das Ordens** (`ordens.npc`, código 9) em Ricarten e Pillai: `tools/ordem/npc.sh ligar|desligar` (`npc_ordem.py`).
- **Mestres** (`sede-*.npc`, código 150 + classe) e **estátuas** (`salao-*.npc`, 180 + classe): `python3 tools/ordem/sede.py`.
- `tools/ordem/titulo_sede.py` desenha o nome do mapa 47 no minimapa.
- GM: `/ordem_gm espelho` põe este personagem como Espelho da classe dele, para teste (sem prêmio, até o servidor reiniciar), e `/ordem_gm casa N` leva à casa da classe N.

VPS: `tools/cidades/atualizar.sh`.
