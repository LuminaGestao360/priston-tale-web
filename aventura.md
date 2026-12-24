# EXP de aventura

Missão, calabouço, caçada, contrato e selo da Jornada também dão EXP: uma parte do nível do personagem. Antes só monstro dava.

| Atividade | Parte do nível | Onde fica o número |
|---|---|---|
| Fechar as missões do dia (por conta) | 5% | `Aventura.txt`, `dia` |
| Desafio de masmorra vencido com prêmio, 3 por dia | 4% cada | `masmorra` |
| Primeira Grande Caçada do dia (por conta) | 3% | `cacada` |
| Selo de Bronze, Prata e Ouro de cada mapa da Jornada | 5%, 10%, 15% | `selo` |
| Contrato de NPC | 5% a 10% | fim da linha do contrato em `Contratos.txt` |

- **Nível alto:** de 140 a 200 tudo diminui aos poucos, até metade (`topo 140 200 50`). No nível 200 não há EXP a ganhar.
- **Voltar a mapa fácil rende pouco:** selo, masmorra e contrato têm um nível máximo (o do capítulo, o da faixa da masmorra e o B da
  faixa de monstros). Quem passou dele ganha a porcentagem daquele nível, não do seu.
- Os contratos do Cavalo, do Hopy e do Festival não dão EXP: o prêmio deles é a montaria.
- Selos ganhos antes desta mudança não pagam EXP atrasada.
- Do nível 100 em diante, quem não fez a 3ª mudança de classe não recebe (o jogo já não guardava EXP nenhuma nesse caso).

## Como funciona

`SrcServer/Aventura.cpp` calcula e manda `smTRANSCODE_ADVENTURE_EXP` (64 bits: 15% de um nível alto não cabe em 32). O jogo soma
com `AddExp64`. A EXP entra em `spEXP_Sent`, que confere o salvamento, e não em `spEXP_Out`, que é só a conta dos monstros
(`exp-conferencia.md`). O jogo antigo ignora a mensagem, então **jogo e servidor vão ao ar juntos**. O texto `AVENTURA-EXP-1` no
server.exe diz ao atualizador que ele tem isso.

Arquivos para a VPS: `Aventura.txt` e `Contratos.txt`. Sem o `Aventura.txt` valem os números da tabela.

## Ritmo normal do servidor

`Aventura_StartExp` aplica duas coisas à EXP de cada monstro, pelo nível de quem recebe, sozinho ou em grupo:

- `normal 300` em `Aventura.txt`: o triplo em todos os níveis, sempre. É o ritmo que só existia com o evento do beta e que o
  Paulo aprovou jogando. Um server.exe sem a marca `EXP-NORMAL-1` ignora a linha.
- `comeco NIVEL PORCENTAGEM`: o extra por cima dele. 200% a mais até o nível 10, 190% no 20, 150% no 30, 125% no 40, 100% no 60,
  75% no 80, 65% no 90, 25% no 100 e nada a partir do 110.

Eventos, poções, pets e a bênção das ajudantes multiplicam por cima. Por isso o evento do beta passou de 300% para 150% na EXP. O
drop dele segue 300%. O arquivo é relido sem reiniciar: `tools/curva/ritmo.sh` troca só ele na VPS.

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
