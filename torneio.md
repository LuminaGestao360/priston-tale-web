# Torneio dos Campeões

Servidor (SrcServer/Torneio.cpp). Arena = o campo PK do servidor (`*PK_FIELD 83` = Rival Ground).
- Cada vitória de jogador contra jogador na arena dá **Pontos de Honra** (10; 2 se o derrotado tem 10+ níveis a menos; o derrotado perde 3). Nível 100+ dos dois, só dentro da janela de horário (`Torneio.txt`, `janela 21 23`), no máximo 3 pontuações por par por dia, nada entre personagens da mesma conta.
- Ranking do mês por classe em `DataServer\Torneio\rank-AAAAMM.txt`.
- Fim do mês: a Final (1 contra 1, os 4 melhores de cada classe) é feita pelo GM. Coroar: `/coroar <classe 1-11> <conta> <personagem>` ou `/coroar auto` (o 1º da Honra de cada classe).
- Campeão por 30 dias (`campeoes.txt`): +15% EXP, +5% ouro (`Torneio.txt`), bônus de Gemas e a Caixa dos Campeões (item `caixa CODIGO`).
- Página: torneio.js (Salão dos Campeões). Linhas `#PTDAILY|T|S|classe|honra|posicao|campeao|diasRestantes|janelaAberta|nivelMin`, `T|C|classe|nome|nivel|dias`, `T|R|pos|nome|nivel|honra`.
