# Conferência de EXP (quedas durante a caça)

## A queda de 22/12/2026: mensagens demais

O log da VPS mostrou o motivo da queda que o Paulo viu: `14:35:50 ... Too many packets ( 266 )( 266 )` (código 5100). O
servidor expulsava quem mandasse mais de 251 mensagens em cerca de 5 s, e a caça automática passa disso. Um servidor que
ficou ocupado também recebe de uma vez tudo que chegou nesse tempo. O limite agora é 3000 (`OnSever.cpp`, texto
`PACOTES-3000` no server.exe). As duas contas de EXP abaixo são outros motivos de queda, achados na leitura do código;
nenhum apareceu no log daquele horário.

## As contas de EXP

O personagem caçava bem por um tempo, aparecia "Conexão perdida com o Servidor" e a tela voltava para o login. O
servidor confere se o jogo não inventou EXP, e as duas contas eram de 2004, quando um monstro dava poucos milhares.
Um monstro do Jardim da Liberdade (campo 46) dá 28 milhões, e com a aura de GM mais de 300 milhões.

1. **EXP que o jogo não contou** (`rsCheckTotalExpMoney`, código 6500 no log). A cada 30 s o jogo diz quanta EXP recebeu.
   O servidor derrubava em 20 s quem tivesse diferença maior que nível x 100 mil (15 milhões no nível 150). O jogo ignora
   a EXP de um monstro que ainda não apareceu para ele, então um único monstro assim já passava do limite até o fim da
   sessão. Um monstro que morre enquanto a mensagem viaja também passava.
2. **Número cheio** (`RecvRecordDataFromClient`, código 6620). Os totais eram de 32 bits e viravam negativos depois de 2,1
   bilhões de EXP desde o login: 76 monstros do nível 150, ou 7 com a aura de GM. O próximo salvamento era recusado e a
   conexão caía 3 s depois.

## Como ficou

- `rsCountExpOut` (`onserver.h`) soma toda EXP enviada em `spEXP_Out` (32 bits, o que viaja) e em `spEXP_Sent` (64 bits, só
  no servidor). O salvamento usa o de 64 bits. EXP de presente do Distribuidor também entra nele.
- Na conferência de 30 s, só é erro o jogo contar **mais** do que foi enviado, em duas conferências seguidas. Contar menos é
  mensagem a caminho.
- No jogo, `CheckServerExp` (`netplay.cpp`) também compara pela diferença, então não erra perto dos 2,1 bilhões.

As contas 1 e 2 são do **server.exe**: a correção só vale depois de atualizar a VPS. O texto `EXP-CONTA-64` no
server.exe diz ao atualizador que ele já tem isso.

## O que foi testado (22/12/2026)

No jogo solo na nuvem, com a correção: o jogo ignorou a EXP de um monstro e a diferença ficou em 345 milhões (servidor
1.910.915.963, jogo 1.565.447.730). Passaram duas conferências e a conexão ficou de pé. Não foi testado com jogador no
servidor da VPS. A causa 2 foi achada na leitura do código.
