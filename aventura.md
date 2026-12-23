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

## EXP a mais nos primeiros níveis

Linhas `comeco NIVEL PORCENTAGEM` de `Aventura.txt` (`Aventura_StartExp`): 400% a mais até o nível 10 (5 vezes), 300% no 20,
170% no 30, 130% no 50, 80% no 70, 40% no 85 e nada a partir do 100. Entre dois pontos muda aos poucos. Vale para cada
personagem pelo próprio nível, sozinho ou em grupo, e multiplica com os outros bônus (o evento do beta triplica por cima).
O arquivo é relido sem reiniciar. Monstros sozinho, sem bônus: até o nível 10, de 199 para 40; até o 20, de 1.194 para 261;
até o 30, de 3.170 para 855.
