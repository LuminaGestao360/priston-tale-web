# Missões diárias (nível 60+)

Só o servidor muda (precisa compilar o server.exe, ver `gm-account.md`).

- Todo dia vêm 4 missões: caçar 100 monstros perto do seu nível (até 10 níveis abaixo do seu), derrotar 1 chefe, caçar 50 monstros em grupo e caçar 200 monstros no total.
- Fechar 3 das 4 fecha o dia e dá o **baú do dia**. Fechar **5 dias na semana** dá o **baú da semana**. Fechar **20 dias no mês** dá o **baú do mês**.
- `/diarias` (ou `/missoes`) mostra o progresso. O baú chega no **Distribuidor de Itens**.
- O progresso fica em `DataServer\Daily\<nn>\<conta>.txt`, por conta. Meia-noite do servidor troca o dia.
- Os prêmios saem de `Daily.txt` (na pasta do server.exe): linhas `dia|semana|mes CODIGO`. **Sem esse arquivo o baú abre sem prêmio.** Escolha só itens de conveniência/cosméticos (nada de Aging Master nem Sheltom de topo).

Código: `SrcServer/Daily.cpp` (contagem no `Daily_OnKill`, chamado onde o abate é creditado em `OnSever.cpp`) e `rsAddPostBoxItem` em `record.cpp`.

Limites desta versão: a missão de "ajudar num chefe" conta só quem dá o golpe final (ou o crédito do abate), e a de Sheltoms não existe ainda.
