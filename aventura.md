# EXP de aventura

Missão, calabouço, caçada, contrato, carta, marco e selo da Jornada também dão EXP: uma parte do nível do personagem.

| Atividade | Base | Onde fica o número |
|---|---|---|
| Fechar as missões do dia (por conta) | 5% | `Aventura.txt`, `dia` |
| Desafio de masmorra vencido com prêmio, 3 por dia | 4% cada | `masmorra` |
| Primeira Grande Caçada do dia (por conta) | 3% | `cacada` |
| Selo de Bronze, Prata e Ouro de cada mapa da Jornada | 5%, 10%, 15% | `selo` |
| Contrato de NPC | 3% a 10% | 14º campo do contrato em `Contratos.txt` |
| Carta do Dragão | 3% a 5% | `Cartas.txt` |
| Marco do Mundo | 2% | `Marcos.txt`, `premio` |

**A base é multiplicada pelo `peso` do nível**, porque um nível leva minutos no 40 e horas no 200:

| Nível | até 50 | 60 | 80 | 100 | 120 | 150 | 200 |
|---|---|---|---|---|---|---|---|
| `peso` | 12 vezes | 10 | 6,5 | 4,5 | 2,2 | 1,7 | 1,5 |
| Um contrato de 8% dá | 96% do nível | 80% | 52% | 36% | 17% | 13% | 12% |
| O dia (missões, 3 masmorras, caçada e um contrato de 5%) dá | 3 níveis | 2,5 | 1,6 | 1,1 | 52% | 39% | 36% |

- Entre dois pontos muda aos poucos. Nenhum prêmio passa de 200% de um nível (`AV_SHARE_MAX`). No nível 200 não há EXP a ganhar.
- O `topo` (que encolhia tudo até a metade no 200) está em 100: não encolhe mais.
- A janela do contrato mostra quanto ele vale para aquele personagem (`Aventura_Worth`), já com o peso e o nível máximo.
- **Voltar a mapa fácil rende pouco:** selo, masmorra e contrato têm um nível máximo (o do capítulo, o da faixa da masmorra e o B da
  faixa de monstros). Quem passou dele ganha a porcentagem daquele nível, não do seu.
- Selos ganhos antes desta mudança não pagam EXP atrasada.
- Do nível 100 em diante, quem não fez a 3ª mudança de classe não recebe (o jogo já não guardava EXP nenhuma nesse caso).

## Como funciona

`SrcServer/Aventura.cpp` calcula e manda `smTRANSCODE_ADVENTURE_EXP` (64 bits: 15% de um nível alto não cabe em 32). O jogo soma
com `AddExp64`. A EXP entra em `spEXP_Sent`, que confere o salvamento, e não em `spEXP_Out`, que é só a conta dos monstros
(`exp-conferencia.md`). O jogo antigo ignora a mensagem, então **jogo e servidor vão ao ar juntos**. O texto `AVENTURA-EXP-1` no
server.exe diz ao atualizador que ele tem isso, e `AVENTURA-PESO-1`, que ele conhece o `peso` (um mais antigo ignora a linha).

Um monstro ou prêmio pode valer vários níveis: `AddExp64` (`playsub.cpp`) sobe todos de uma vez, e `CheckLevel` (`sinCharStatus.cpp`)
dá os pontos de cada um. Antes subia um nível por vez, o personagem ficava atrás da própria EXP e a barra mostrava 200%, 300%.

Na VPS: `tools/curva/atualizar.sh` troca o server.exe e as listas (inclui a Companhia), depois do Publish no Lovable. Sem o `Aventura.txt`
valem os números da base, sem `peso`.

## Ritmo normal do servidor

`Aventura_StartExp` aplica duas coisas à EXP de cada monstro, pelo nível de quem recebe, sozinho ou em grupo:

- `normal 300` em `Aventura.txt`: o triplo em todos os níveis, sempre. É o ritmo que só existia com o evento do beta e que o
  Paulo aprovou jogando. Um server.exe sem a marca `EXP-NORMAL-1` ignora a linha.
- `comeco NIVEL PORCENTAGEM`: o extra por cima dele. 200% a mais até o nível 10, 190% no 20, 150% no 30, 125% no 40, 100% no 60,
  75% no 80, 65% no 90, 25% no 100 e nada a partir do 110.

Eventos, poções, pets e a bênção das ajudantes multiplicam por cima. Por isso o evento do beta passou de 300% para 150% na EXP. O
drop dele segue 300%. Em 29/12/2026 a EXP do beta foi para 100% (sem bônus); as colunas "com o beta" abaixo são de antes. O arquivo é relido sem reiniciar: `tools/curva/ritmo.sh` troca só ele na VPS.

**24/12/2026:** o extra começava em 500% (18 vezes com o triplo) e era fácil demais. O PR 213 baixou para 50% e ficou difícil demais.
Este é o meio termo entre os dois. Do 110 em diante os três são iguais.

Sozinho e sem poção nem bênção, sempre no melhor mapa aberto (`python3 tools/curva/ritmo.py`). As horas são estimativa, não medida
em jogo. O `/jornada` e as missões dão EXP a mais, que não entra aqui.

| Até o nível | Monstros no ritmo de 500% | Monstros no PR 213 | Monstros agora | Horas agora | Horas agora, com o beta |
|---|---|---|---|---|---|
| 10 | 8 | 30 | 15 | menos de 0,1 | menos de 0,1 |
| 20 | 53 | 203 | 103 | 0,2 | 0,1 |
| 40 | 406 | 1.735 | 828 | 1,3 | 0,9 |
| 60 | 1.756 | 7.686 | 3.651 | 5 | 3,3 |
| 80 | 6.855 | 25.210 | 13.041 | 16 | 11 |
| 100 | 23.558 | 57.042 | 35.755 | 40 | 27 |
| 120 | 58.865 | 95.132 | 71.928 | 77 | 52 |
| 150 | 203.472 | 239.739 | 216.535 | 216 | 144 |
| 200 | 498.843 | 535.110 | 511.906 | 511 | 341 |

## Caçar ou fazer missões

`python3 tools/curva/missoes.py 2` joga 2 horas por dia com quem só caça e com quem faz missões e caça no tempo que sobra. Com o beta, sem
poção, bênção nem grupo. O tempo de cada missão é suposição, e selos, cartas e marcos ficam fora da conta.

| Até o nível | Só caçando | Com missões, antes do `peso` | Com missões agora |
|---|---|---|---|
| 60 | 3,5 h | 7,8 h | 3,6 h |
| 80 | 11 h | 19 h | 9 h |
| 100 | 27 h | 39 h | 18 h |
| 120 | 51 h | 68 h | 36 h |
| 160 | 178 h | 189 h | 127 h |
| 200 | 338 h | 345 h | 232 h |

Antes, quem fazia missão subia mais devagar do que quem só caçava. Do 60 em diante, mais da metade da EXP de quem faz missões vem delas.

## Nível 99 e a 3ª mudança de classe

Sem a 3ª mudança de classe (missão do nível 60 em diante), a barra para no fim do nível 99. O que passaria do limite enche a barra até ali (`AddExp64`, playsub.cpp): antes de 29/12/2026 a caça ou o prêmio inteiro se perdia. No 99 o servidor avisa isso junto do prêmio. Do 100 em diante sem ela, nada dá EXP (`Aventura_NeedsClass`), e o contrato diz "Sem EXP até a 3ª mudança de classe" antes da entrega.
