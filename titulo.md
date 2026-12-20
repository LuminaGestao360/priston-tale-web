# Títulos sob o nome

- Servidor (SrcServer/Titulo.cpp): os títulos vêm da Jornada (capítulo concluído / dominado, prêmios `TITULO` do Jornada.txt) e do Torneio (Campeão de <classe>, 30 dias). A escolha do jogador fica em `DataServer\Titulo\...` (vazio = o mais novo, `-` = nenhum).
- A página pede com `/diarias_dados` (`#PTDAILY|U|S|escolhido|qtd`, `U|T|n|texto`) e escolhe com `/titulo_usar N` (0 automático, -1 nenhum).
- O jogo (AutoHunt.cpp) pede `/titulos_mapa` a cada 20 s e ao trocar de mapa; o servidor responde `#PTTITLE|-|` e `#PTTITLE|nome|titulo` só dos jogadores do mesmo mapa (netplay.cpp guarda, playmain.cpp desenha pequeno sob o nome). Texto sem acentos (a fonte do nome não tem UTF-8).
