# Torneio dos Campeões

Tudo automático, no servidor (`SrcServer/Torneio.cpp`). O mapa é o Rival Ground (campo 83, `*PK_FIELD 83`; sem essa linha
o servidor usa o 83 sozinho). Só o Torneio usa esse mapa: não tem portão nem monstros, e a entrada é a janela do site.

## Todo dia: a Arena (`janela 21 23` em Torneio.txt)

- 10 minutos antes: aviso para todos e a porta abre (nível 100+). No horário, a luta começa a valer.
- Cada vitória dá **Pontos de Honra**: 10 (2 se o derrotado tem 10+ níveis a menos; o derrotado perde 3). No máximo 3
  pontuações por par por dia, nada entre personagens da mesma conta.
- Quem cai se levanta sozinho em 3 segundos, com a vida cheia, em outro ponto da arena, sem perder EXP nem ouro.
- Fora do horário ninguém fere ninguém lá dentro.

## Último sábado do mês: a Final (`final 21 0`)

- Aviso 10 minutos antes; nesse dia a Arena diária dá lugar à Final. Qualquer nível pode entrar para assistir.
- Lutam os 4 melhores de cada classe em Honra **que estiverem na Arena** na hora (quem falta dá lugar ao próximo).
  1º x 4º e 2º x 3º ao mesmo tempo, em cinco pontos do mapa; depois as decisões, uma por vez, no centro.
- O servidor leva os dois ao lugar, dá 15 segundos de preparo (mais 20 de espera), enche a vida e solta o duelo. Só os dois
  se ferem, mesmo do mesmo clã ou grupo. Perde quem cai, sai do mapa ou fica 10 segundos fora do ar. Em 180 segundos
  (`duelo`), vence quem tem mais vida em porcento; empate, o melhor colocado.
- Um só presente na classe: campeão direto. Nenhum: o 1º em Honra.
- Servidor reiniciado no meio: a Final volta em 3 minutos com as classes que faltam. Servidor fora do ar a noite toda: no dia
  seguinte o ranking decide.
- O mapa não tem portão: 1 minuto depois do fim, quem ainda estiver na Arena volta sozinho à cidade.
- A temporada de Honra vai do dia seguinte a uma Final até a próxima.

Campeão por 30 dias: +15% EXP, +5% ouro, Gemas e a Caixa dos Campeões (`Torneio.txt`).

## Comandos

- Jogador (a janela manda): `/torneio_entrar`, `/torneio_sair`, `/torneio_chaves`.
- GM: `/torneio_ensaio` abre a porta e, 1 minuto depois, faz uma Final de mentira com até 4 personagens que estiverem na
  Arena, de qualquer classe e nível, sem prêmio. `/torneio_final` começa a Final de verdade em 1 minuto.
  `/torneio_parar` interrompe (a Final não reabre sozinha nesse dia; `/torneio_final` retoma e, sem isso, no dia seguinte o ranking decide). `/coroar <classe 1-11> <conta> <personagem>` e `/coroar auto` continuam.

## Arquivos e protocolo

- `DataServer\Torneio\rank-AAAAMM.txt` (temporada), `campeoes.txt`, `final-AAAAMM.txt` (classes já coroadas; `fim`).
- As linhas `#PTDAILY|T|...` estão no topo de `Torneio.cpp`; a página é `torneio.js`.
- Jogo: o servidor diz a cada um quem ele pode ferir (`smCOMMAND_PLAY_PK_FIELD`, `EParam`: 0 todos, -1 ninguém, senão o
  adversário) e confere cada golpe (`Torneio_CanHit`). A caça automática não ataca jogadores.
- Antes a arena não funcionava: o servidor só ligava a luta em mapas com arquivo de monstros ou NPCs, e este não tem nenhum.
