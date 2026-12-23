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
- Os seis contratos do Cavalo não dão EXP: o prêmio deles é a montaria.
- Selos ganhos antes desta mudança não pagam EXP atrasada.
- Do nível 100 em diante, quem não fez a 3ª mudança de classe não recebe (o jogo já não guardava EXP nenhuma nesse caso).

## Como funciona

`SrcServer/Aventura.cpp` calcula e manda `smTRANSCODE_ADVENTURE_EXP` (64 bits: 15% de um nível alto não cabe em 32). O jogo soma
com `AddExp64`. A EXP entra em `spEXP_Sent`, que confere o salvamento, e não em `spEXP_Out`, que é só a conta dos monstros
(`exp-conferencia.md`). O jogo antigo ignora a mensagem, então **jogo e servidor vão ao ar juntos**. O texto `AVENTURA-EXP-1` no
server.exe diz ao atualizador que ele tem isso.

Arquivos para a VPS: `Aventura.txt` e `Contratos.txt`. Sem o `Aventura.txt` valem os números da tabela.

## EXP a mais do nível 1 ao 110

Linhas `comeco NIVEL PORCENTAGEM` de `Aventura.txt` (`Aventura_StartExp`): 500% a mais até o nível 10 (6 vezes), 450% no 20,
400% do 30 ao 40, 350% no 50, 300% no 60, 250% no 70, 200% no 80, 120% no 90, 40% no 100 e nada a partir do 110. Entre dois
pontos muda aos poucos. Vale para cada personagem pelo próprio nível, sozinho ou em grupo, e multiplica com os outros bônus
(o evento do beta triplica por cima, e a poção de EXP por cima dos dois). O arquivo é relido sem reiniciar.

Monstros até chegar ao nível, sozinho e sem poção (contas com as tabelas do jogo):

| Até o nível | Sem nada | Só o extra | Extra e evento do beta |
|---|---|---|---|
| 10 | 199 | 33 | 11 |
| 20 | 1.194 | 206 | 69 |
| 40 | 6.256 | 1.199 | 400 |
| 60 | 23.227 | 5.052 | 1.684 |
| 80 | 81.224 | 22.066 | 7.355 |
| 100 | 208.156 | 83.452 | 27.817 |
