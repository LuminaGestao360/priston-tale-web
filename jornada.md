# Jornada: A Maré do Esquecimento (capítulos de mapas com selos)

Só o servidor muda (server.exe + `Jornada.txt`). A janela é do site (`jornada.js` no eternalpriston).

- Cada personagem tem a sua Jornada. O servidor conta os monstros que ele mata em cada mapa do capítulo. **Todo monstro conta, em qualquer nível**; chefes contam também como chefe.
- Cada mapa dá três selos: **Bronze**, **Prata** e **Ouro** (quantidade de monstros e, nos mapas com chefe, chefes). No primeiro Bronze da vida o jogador recebe o aviso **"Primeiro Selo"**.
- **Capítulo concluído** = Bronze em todos os mapas dele. **Capítulo dominado** = Ouro em todos. Cada um dá os seus prêmios no **Distribuidor de Itens** (título, poções e tempo de EXP).
- Os títulos aparecem sob o nome (`titulo.md`).
- `/jornada` mostra um resumo no chat.

## O arquivo `Jornada.txt` (na pasta do server.exe)

Exemplo pronto em `[project]/dist/server/Jornada.txt` (capítulos 1 a 12, níveis 1 a 200). Em UTF-8. O servidor lê de novo a cada 5 minutos: dá para mudar sem compilar nem reiniciar. Sem o arquivo a Jornada fica desligada ("em breve").

```
capitulo 1 | O Despertar | Níveis 1 a 40 | história curta (até uns 200 caracteres)
mapa fore-1 | Jardim da Liberdade | 20 150 300 | 0 1 2
premio concluir TITULO | Título: Desperto da Maré
premio concluir BI179*2 | 2 Poções de EXP (1 hora cada)
premio concluir LEMBRANCAS*100 | 100 Lembranças
premio ouro BI180 | Poção de EXP 100% (1 hora)
```

- `mapa`: nomes do arquivo do mapa (sem pasta e sem extensão; vários separados por vírgula, como `dun-1,o_dun-1`), nome na janela, monstros para Bronze/Prata/Ouro, chefes para Bronze/Prata/Ouro. O primeiro nome é a chave do progresso: não troque depois de no ar.
- `premio concluir|ouro CODIGO[*QUANTOS] | TEXTO`: CODIGO = item de `GameServer\OpenItem` (até 20 por linha), `TITULO` (sem item) ou `LEMBRANCAS` (vão direto para a conta). Texto `-` = não aparece na janela. Os 7 dias do Passe de quem domina um capítulo estão no código e aparecem sozinhos na janela.
- Regras dos limites (capítulos 1 a 8, níveis 1 a 145): 1º mapa 20 / 150 + chefe / 300 + 2 chefes; resto do cap. 1 50 / 250 + chefe / 450 + 2 chefes; cap. 2 150 / 600 + chefe / 1200 + 3 chefes (o Ouro dos dois primeiros caiu: quem sobe passava do mapa antes); mapas sem chefe ~30% mais monstros.
- Capítulos 3 a 8: 300 / 1000 + chefe / 3000 + 3 chefes; o último mapa de cada um pede 1 / 3 / 6 chefes. Os prêmios crescem um pouco a cada capítulo.

- Capítulos 9 a 12 (145 a 200): os mapas difíceis `o_...` (Novo Jogo+) e as 4 masmorras de Laxe, com os limites dos capítulos 3 a 8. Os mapas `o_...` deixaram de contar para os mapas normais dos capítulos 1 e 2; só `o_dun-1..3` ainda contam.

## O que conta como chefe

`Jornada_IsBoss` (`Jornada.cpp`; também usado em `Daily.cpp`, `Contratos.cpp` e `Ordem.cpp`): monstro com `*두목` no `.inf` **ou** chefe da lista do mapa (`.spm`). Só a classe não basta: Kelvezu, Mokova, Tulla, Draxos, Greedy, Yagditha, Midranda, Flame Maiden, Aragonian, Deius, Samsara e os chefes do Novo Jogo+ não têm `*두목`, e sem a lista os capítulos 5 a 8 não fechavam. Convidados de festa mais fracos que todos os monstros do mapa (Spooky, nível 8) não contam.

O chefe conta para **todos no mapa que tiraram pelo menos 2% da vida dele e para os grupos deles** (`Jornada_OnDeath` guarda quem bateu; `rsOpenBossMonster` cria a lista em todo chefe de mapa).

As horas dos chefes no `.spm` são horas de **relógio** do servidor (`GetLocalTime`, Brasília), num minuto sorteado por dia (1 a 45), e não horas do jogo.

Se mudar mapa, nível ou chefe, mude também a tabela `MAPS` de `jornada-historia.js` no site.

## Progresso e janela

- Fica em `DataServer\Jornada\<nn>\<personagem>.txt` (`F` aviso dado, `M chave monstros chefes selo`, `C capítulo concluído dominado`). O selo guardado nunca desce.
- `Settle` grava o arquivo **antes** de entregar qualquer prêmio: se não conseguir gravar, não entrega nada (antes, os prêmios do capítulo podiam sair de novo a cada monstro). Ele também roda quando a janela pede os dados: se os limites do `Jornada.txt` baixaram ou um mapa saiu de um capítulo, o que já era devido chega ali, sem precisar matar mais um monstro.
- A janela pede os dados junto com as missões (`/diarias_dados`, `Daily.cpp`): depois da linha das missões o servidor manda linhas `#PTDAILY|J|...` (formato no começo de `Jornada_SendData`). Elas têm menos de 8 campos `|`, então a janela de missões antiga as ignora. Por isso o game.wasm não precisa mudar.
- Avisos de selo e capítulo: uma linha `#PTDAILY|J|N|tipo;texto` (a página mostra um destaque) e a mesma frase no chat.

Código: `SrcServer/Jornada.cpp` (`Jornada_OnKill`, chamado onde o abate é creditado em `OnSever.cpp`, ao lado do `Daily_OnKill`).

Limites desta versão: os monstros contam só para quem recebe o crédito do abate (os chefes, para todos que participaram); invocações não contam.

## Atualizar a VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/jornada/atualizar.sh -o /root/jornada.sh && bash /root/jornada.sh
```

Baixa o server.exe da release `server64-latest` e o `Jornada.txt`, faz backup em `/opt/priston/backup-jornada-<data>` e, se a porta 10017 não abrir em 2 minutos, volta tudo sozinho.

## Força dos Selos

Cada mapa vale até 6 de força: Bronze 1, Prata mais 2, Ouro mais 3 (64 mapas, 384 no total). A soma dá 20 graus, com os
limites em `GradeNeed` (`SrcServer/Jornada.cpp`): 3, 8, 15, 23, 32, 42, 53, 65, 78, 92, 107, 123, 140, 158, 177, 197, 218,
240, 265 e 300. Cada grau dá 5 pontos de status e 15 de vida; a cada dois graus, 1 ponto de habilidade (`SELO_*`,
`sinbaram/sinQuest.h`). No grau 20: 100 de status, 300 de vida e 10 de habilidade. Não se compra: só vem de jogar.

- O grau fica nos bits 16 a 20 de `dwLevelQuestLog`, que já é salvo com o personagem. Quem manda é o servidor: ele calcula
  pelos selos na entrada, impõe o valor a cada gravação (`record.cpp`, `rsPLAYINFO.SealGrade`) e avisa o jogo quando sobe
  (`smTRANSCODE_SEAL_GRADE`). Quem já tem selos recebe na próxima entrada. Um grau ganho não volta atrás.
- Os pontos e a vida precisam do programa novo do jogo e do server.exe novo; um sem o outro não quebra nada.
- A janela da Jornada recebe as linhas `#PTDAILY|J|G|` (o grau dele) e `#PTDAILY|J|K|` (o que cada um dos 20 graus pede e dá).
