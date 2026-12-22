# Missões diárias (nível 10+)

Só o servidor muda (precisa compilar o server.exe, ver `gm-account.md`).

- Todo dia vêm 4 missões: caçar monstros perto do seu nível (até 10 níveis abaixo do seu), derrotar 1 chefe, caçar em grupo e caçar no total. As metas crescem com o nível (`DailyBand`, `Daily.cpp`):

| Nível | Perto do nível | Chefe | Em grupo | No total | Fecham o dia |
|---|---|---|---|---|---|
| 10 a 29 | 40 | 1 | 20 | 80 | 2 de 4 |
| 30 a 59 | 70 | 1 | 35 | 140 | 3 de 4 |
| 60 ou mais | 100 | 1 | 50 | 200 | 3 de 4 |

- Fechar o dia dá o **baú do dia**. Fechar **5 dias na semana** dá o **baú da semana**. Fechar **20 dias no mês** dá o **baú do mês**. O baú é o da faixa do personagem que fechou.
- `/diarias` (ou `/missoes`) mostra o progresso. O baú chega no **Distribuidor de Itens**.
- O progresso fica em `DataServer\Daily\<nn>\<conta>.txt`, por conta. Meia-noite do servidor troca o dia.
- Os prêmios saem de `Daily.txt` (na pasta do server.exe): linhas `dia|semana|mes CODIGO` (60 ou mais) e `dia10`, `dia30`, `semana10`, `semana30`, `mes10` (faixas menores). **Sem esse arquivo o baú abre sem prêmio.** Escolha só itens de conveniência/cosméticos (nada de Aging Master nem Sheltom de topo).

Código: `SrcServer/Daily.cpp` (contagem no `Daily_OnKill`, chamado onde o abate é creditado em `OnSever.cpp`) e `rsAddPostBoxItem` em `record.cpp`.

Limites desta versão: a missão de "ajudar num chefe" conta só quem dá o golpe final (ou o crédito do abate), e a de Sheltoms não existe ainda.
