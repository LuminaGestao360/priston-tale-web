# Ordens de classe

Cada classe tem uma Ordem, com um Mestre, uma história e uma sede. O texto todo fica no site (`ordem-historia.js`); aqui
ficam as contas, os prêmios e o lugar. Código: `SrcServer/Ordem.cpp`. Marca no server.exe: `ORDEM-2`.

## O caminho do jogador

1. **Juramento** (nível 20): pelo Mestre das Ordens das cidades ou por Meus títulos. O Mestre da classe conta a história e o
   jogador jura (`/ordem_juramento`).
2. **Sede das Ordens**: o mapa 47, a antiga Ricarten, que estava sem uso. Só entra quem jurou (`/ordem_sede`, botão na
   janela); `/ordem_sair` volta para a cidade do reino. Não dá para ir morto, do PVP, do Sod ou do castelo. Os 11 Mestres
   ficam em roda no jardim, com armazém e loja de poções. Clicar em um Mestre abre a Ordem dele.
3. **Provas**: uma para cada posto, com três tarefas. Monstros de um mapa da classe, chefes em qualquer lugar e desafios de
   masmorra vencidos no nível certo.

   | Posto | Nível | Monstros | Chefes | Desafios |
   |---|---|---|---|---|
   | Companheiro | 20 | 200 | 1 | 1 |
   | Veterano | 50 | 500 | 5 | 3 |
   | Mestre da Ordem | 90 | 1000 | 15 | 10 |

4. **O posto** é entregue na Sede (`/ordem_posto`): título sob o nome (`Titulo.cpp`) e prêmio no Distribuidor. Quem chega a
   Mestre é anunciado a todos.
5. **Disputa da semana**: de segunda a domingo, horário de Brasília. A Ordem soma os seus 10 melhores membros, então classe
   cheia não leva vantagem. Na virada a campeã é anunciada e quem fez 100 pontos ou mais ganha Lembranças.

Nada aqui dá força de combate. Todos os números ficam em `dist/server/Ordem.txt`, relido a cada 5 minutos.
Ao trocar o mapa de uma classe em `lugar`, troque também o texto da prova em `ordem-historia.js`.

## Quem já estava em uma Ordem

O posto continua. O que já tinha caçado vale a mesma parte da prova nova: quem fez metade dos 5000 monstros de antes começa
com metade da caçada de Veterano (`Convert`).

## Dados

- `DataServer\Ordem\<hash>\<personagem>.txt`: jurou, monstros, chefes, posto, classe, e as três tarefas da prova atual.
- `DataServer\Ordem\semana.txt` e `campea.txt`: os pontos da semana e a última campeã.

## NPCs

- **Mestre das Ordens** (`ordens.npc`, código 9) em Ricarten e Pillai: `tools/ordem/npc.sh ligar|desligar` (`npc_ordem.py`).
- **Mestres da Sede** (`sede-*.npc`, códigos 151 a 161 = 150 + classe): `python3 tools/ordem/sede.py` escreve os `.npc` e o
  `o_village-2.ase.spc`. Os nomes são os de `ordem-historia.js`. `*이동범위 0` deixa o NPC parado, mesmo com modelo que anda.
- `tools/ordem/titulo_sede.py` desenha o nome do mapa no minimapa.

VPS: `tools/cidades/atualizar.sh`.
