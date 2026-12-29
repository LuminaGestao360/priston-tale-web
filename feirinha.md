# Feirinha de Ricarten e de Pillai

Pedido do dono (29/12/2026): colocar lojinhas na cidade, porque quem entra acha o jogo vazio e vai embora. Tem que ser **orgânico e saudável**.

Por isso os mercadores são personagens do jogo, não jogadores de mentira: nome com ", Mercador", cor de NPC no balão, fala de NPC. Não têm conta, não entram no contador de online e ninguém confunde com a loja de um jogador.

| Mercador | Lugar | Vende |
|---|---|---|
| Rosa | Ricarten, avenida da praça oeste | Poções e Teleport Core |
| Lino | idem | Arcos e dardos |
| Bento | idem | Espadas e adagas |
| Celeste | idem | Cajados, mantos e contas |
| Tomé | Ricarten, pátio do Mestre Verkan | Armaduras, escudos, botas e luvas |
| Clara | idem | Poções e Teleport Core |
| Gil | idem | Machados, martelos, garras e braçadeiras |
| Dalva | Pillai, praça central, ao sul | Poções e Teleport Core |
| Íris | idem | Cajados, mantos, contas e peças do Xamã |
| Caio | idem | Arcos e dardos |

**Economia:** só vendem o que as lojas das cidades já vendiam, de iniciante, pelo mesmo preço (o preço é do item, não do NPC). Não ponha aqui item que não se compra em outra loja.

A lojinha de jogador que fica aberta por 3 dias (`lojinha.md`) é outra coisa e não mudou.

## Como é feito

- **Barracas**: `tools/multiverso/feira.py` gera `data/Field/Ricarten/mv_feira`, `mv_feira_l`, `mv_pi_feira` (`.smd`) e `mv_tenda.bmp`. Peças e pinturas dos mapas do próprio jogo. Sem colisão: por isso ficam encostadas na beirada. Carregadas em `field.cpp`.
- **Mercadores**: `GameServer/NPC/feira-*.npc`, postos no mapa por `tools/cidades/npc_cidades.py` (o `feira.py` escreve na tela o lugar de cada um).
- **Balão**: `[project]/src/Feirinha.cpp`, pelo nome do NPC. Até 30 letras, senão quebra a palavra no meio.
- Mercador novo: barraca em `GRUPOS`, `.npc`, linha em `NOVOS`, linha em `Feirinha.cpp` e arquivo em `tools/cidades/arquivos.txt`.
- Cuidado em Pillai: o Refúgio dos Companheiros (`pets.md`) ocupa x 1888 a 2008 na mesma beirada, e o Newter fica em x 2319.

## Peso

Medido no jogo de teste em tela de celular (844x390), sem placa de vídeo, olhando direto para a feira, com e sem ela: 99 ms por quadro com, 95 ms sem (média de 4 vistas, 4% a mais; por vista, de -2% a +9%). Uns 2,5 MB baixados uma vez. Falta medir em telefone de verdade.

## Publicar

1. VPS: `tools/cidades/atualizar.sh` (leva os mercadores e as barracas; reinicia o servidor).
2. Site: lista de arquivos em `src/lib/multiverso-manifest.ts`, `GAME_COMMIT` e `GAME_BUILD`; depois Publicar no Lovable.
