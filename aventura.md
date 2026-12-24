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
- `comeco NIVEL PORCENTAGEM`: o extra do começo, multiplicado por cima. 500% a mais até o nível 10, 450% no 20, 400% do 30 ao
  40, 350% no 50, 300% no 60, 250% no 70, 200% no 80, 120% no 90, 40% no 100 e nada a partir do 110.

Eventos, poções e pets multiplicam por cima. Por isso o evento do beta passou de 300% para 150% na EXP. O drop dele segue 300%.
O arquivo é relido sem reiniciar.

Monstros somados até chegar ao nível, sozinho e sem poção (contas com as tabelas do jogo, `tools/curva`):

| Até o nível | Antes, sem evento | Normal | Normal e evento 150% | Normal e evento 300% |
|---|---|---|---|---|
| 10 | 33 | 11 | 7.4 | 3.7 |
| 20 | 206 | 69 | 46 | 23 |
| 30 | 582 | 194 | 129 | 65 |
| 40 | 1.199 | 400 | 267 | 133 |
| 50 | 2.462 | 821 | 547 | 274 |
| 60 | 5.052 | 1.684 | 1.123 | 561 |
| 70 | 10.495 | 3.498 | 2.332 | 1.166 |
| 80 | 22.066 | 7.355 | 4.903 | 2.452 |
| 90 | 43.390 | 14.463 | 9.642 | 4.821 |
| 100 | 83.452 | 27.817 | 18.545 | 9.272 |
| 110 | 136.451 | 45.484 | 30.322 | 15.161 |
| 120 | 206.517 | 68.839 | 45.893 | 22.946 |
| 130 | 322.052 | 107.351 | 71.567 | 35.784 |
| 140 | 455.595 | 151.865 | 101.243 | 50.622 |
| 150 | 594.282 | 198.094 | 132.063 | 66.031 |
| 160 | 763.876 | 254.625 | 169.750 | 84.875 |
| 170 | 932.022 | 310.674 | 207.116 | 103.558 |
| 180 | 1.092.995 | 364.332 | 242.888 | 121.444 |
| 190 | 1.237.836 | 412.612 | 275.075 | 137.537 |
