# Grandes Caçadas

Quatro vezes por dia (12h, 16h, 19h e 22h, Brasília), por 30 minutos, aparece um chefe forte para cada faixa de nível: 10 a 44, 45 a 79 e 80 a 139. Todos que ajudarem a derrubar ganham o prêmio, não só quem deu o último golpe. Existe para juntar no mapa quem ainda está longe do nível 140.

- **Quem ganha**: quem tirou pelo menos 2% da vida do chefe, e quem está no grupo de alguém que tirou (a sacerdotisa que curou), no mesmo mapa e dentro da faixa. Uma vez por caçada e por conta.
- **Prêmio**: 20 Lembranças, 3 poções de vida e 3 de mana da faixa. Na primeira caçada do dia da conta, também 1 hora de EXP (BI179). O chefe solta equipamentos da faixa como qualquer chefe.
- **Nível alto não atrapalha**: acima do nível máximo da faixa o golpe não fere o chefe (`Cacadas_CanHit`, chamado em `rsKS_CanHit`, `Svr_Damge.cpp`).
- **Onde**: `Cacadas.txt` diz os mapas; em cada horário o servidor escolhe um por faixa, em rodízio. O lugar no mapa é sorteado entre os pontos de nascimento dos monstros. O chefe entra quando o primeiro jogador chega ao mapa e some no fim se ninguém o derrubar.
- **Aviso** no jogo 10 minutos antes, na abertura e na queda do chefe (com o destaque: quem mais feriu).

Arquivos: `[project]/src/SrcServer/Cacadas.cpp` (regras e linhas `#PTDAILY|H|...` para a página), `[project]/dist/server/Cacadas.txt` (horários, prêmios, faixas e mapas; lido de novo a cada 5 minutos, nunca durante uma caçada), `tools/cacadas/chefes.py` (escreve os seis `HUNT_*.inf`). A janela é `cacadas.js`, no site; "Ir até o chefe" usa `PtWeb_GoToPoint` (`AutoHunt.cpp`). A conta guarda a última caçada em `DataServer\Cacadas\<nn>\<conta>.txt`.

Os chefes têm arquivos próprios, com nome fixo, porque na VPS o tradutor de nomes troca o nome dos monstros originais e o servidor procura o chefe pelo nome.

Ensaio, para o GM: `/cacada_ensaio` abre uma caçada agora e `/cacada_parar` fecha. Na VPS: `tools/noite/atualizar.sh`.
