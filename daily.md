# Missões diárias (nível 10+)

Só o servidor muda (precisa compilar o server.exe, ver `gm-account.md`).

- Todo dia vêm 4 missões. Duas são fixas (monstros perto do seu nível, até 10 abaixo, e monstros no total) e duas mudam com o dia: mapa do dia, chefe, em grupo ou monstros do seu nível para cima (`DailyPair`, `Daily.cpp`). Chefe e grupo nunca caem no mesmo dia, então quem joga sozinho sempre consegue fechar. As metas crescem com o nível (`DailyBand`):

| Nível | Perto do nível | Mapa do dia | Nível para cima | Chefe | Em grupo | No total | Fecham o dia |
|---|---|---|---|---|---|---|---|
| 10 a 29 | 40 | 30 | 25 | 1 | 20 | 80 | 2 de 4 |
| 30 a 59 | 70 | 50 | 45 | 1 | 35 | 140 | 3 de 4 |
| 60 ou mais | 100 | 80 | 65 | 1 | 50 | 200 | 3 de 4 |

- O **mapa do dia** sai das linhas `mapa` do `Daily.txt`, pela faixa de nível, um por vez. Nos níveis baixos valem dois mapas, um de cada reino. Do 145 em diante são os mapas do Novo Jogo+. A janela mostra o botão "Ir".
- O jogo avisa no chat cada missão feita e quantas faltam para o baú.
- Fechar o dia dá o **baú do dia**. Fechar **5 dias na semana** dá o **baú da semana**. Fechar **20 dias no mês** dá o **baú do mês**. A semana vira na segunda-feira, à meia-noite. O baú é o da faixa do personagem que fechou.
- `/diarias` (ou `/missoes`) mostra o progresso. O baú chega no **Distribuidor de Itens**.
- O progresso fica em `DataServer\Daily\<nn>\<conta>.txt`, por conta. Meia-noite do servidor troca o dia.
- Os prêmios saem de `Daily.txt` (na pasta do server.exe, lido de novo a cada 5 minutos): linhas `dia|semana|mes CODIGO` (60 ou mais) e `dia10`, `dia30`, `semana10`, `semana30`, `mes10` (faixas menores). **Sem esse arquivo o baú abre sem prêmio.** Escolha só itens de conveniência/cosméticos (nada de Aging Master nem Sheltom de topo).

Código: `SrcServer/Daily.cpp` (contagem no `Daily_OnKill`, chamado onde o abate é creditado em `OnSever.cpp`) e `rsAddPostBoxItem` em `record.cpp`.

Limites desta versão: a missão de Sheltoms não existe ainda.

O chefe conta para todos que ajudaram: quem tirou 2% da vida ou acertou 10 golpes, e o grupo dele por perto (`Chefes_HelpKill`, `Chefes.cpp`). Vale também para os contratos de chefe. As missões que não têm mapa certo dizem um bom mapa para o nível, e a de chefe diz onde e quando vem o próximo (`#PTDAILY|DIA|M`). Do nível 140 para cima, "do seu nível" quer dizer 140 ou mais, e a missão diz isso.
