# NPCs das cidades

Quem fica onde, quando o dono pede para mudar um NPC de lugar. As posições ficam nos arquivos `GameServer/Field/village-2.ase.spc` (Ricarten) e `pilai.ase.spc` (Pillai).

| NPC | Lugar | Por quê |
|---|---|---|
| Sacerdote do Templo (Ricarten) | Alto da ponte estreita entre as torres azuis: x 970, z -18465, altura 431 | Pedido do dono: é o lugar mais bonito para casar |
| Sacerdote do Templo (Pillai) | Perto da fonte: x 1698, z 75247 | Não mudou |
| Ajudante Pria (Ricarten) | Ao lado do portão de saída: x 2300, z -15650, altura 156 | A bênção conta em tempo corrido, então o jogador pega na hora de ir caçar |
| Ajudante Pria (Pillai) | Perto do portão de saída: x 1907, z 73728 | Não mudou |
| Tratador de Montarias (Ricarten) | Praça ao lado do armazém: x 470, z -17110, altura 206 | Conta como ganhar o Cavalo pela missão e abre a Loja em Montarias |
| Cavalo, 2 galinhas e porco (Ricarten) | Soltos na mesma praça | Enfeite: andam em volta e respondem ao clique |
| Stella (Jardim da Liberdade) | Onde sempre esteve: x 1681, z -13908 | Não fazia nada; agora dá 5 missões (contratos 301 a 305, níveis 1 a 15) |
| Flautista Noa (Estrada do Vento, 1º mapa de Pillai) | Na chegada: x 1800, z 69780, altura 498 | O mapa não tinha NPC; dá 5 missões (contratos 311 a 315) |
| Lojas [TESTE] | Fora das duas cidades | Os itens estão na Loja |

O casamento funciona em qualquer ponto de Ricarten ou Pillai: o servidor pede os dois na mesma cidade e perto um do outro, não perto do Sacerdote.

## Como mudar

- `tools/cidades/npc_cidades.py`: lista `LUGARES` (arquivo do NPC, x, z, altura, ângulo; 0 = virado para o sul). O lugar do Sacerdote vem de `tools/casamento/npc_casamento.py`.
- A altura não é corrigida pelo servidor: tire do relevo do mapa (`data/Field/Ricarten/village-2.smd`), e na ponte use a do piso de cima.
- NPC que ainda não está no mapa: lista `NOVOS` do mesmo arquivo. O Refúgio dos Companheiros (`pets.md`) também entra por ela quando faltar, com os lugares de `tools/pets/npc_pets.py`.
- VPS: `tools/cidades/atualizar.sh`. Ensaia numa cópia antes de parar o jogo e só reinicia se algo mudou.

## O que faz a janela abrir

`*텔레포트 N` no arquivo `.npc`. De 21 a 29 o programa do jogo abre os Contratos. De 30 em diante o servidor avisa a página (`Svr_Damge.cpp`), sem mudar o programa do jogo: 30 abre a Loja em Montarias (`#PTDAILY|L|A|Montarias`, `loja.js`) e 31 ou mais abre os Contratos daquele NPC (`#PTDAILY|K|A|N`, `contratos.js`).

## Bichos soltos

`tools/cidades/animais.py` transforma os modelos das montarias em modelos de NPC (`data/char/npc/cavalo`, `galinha`, `porco`, com cópia na pasta do servidor). Ele desvira a galinha e o porco, que nas montarias são virados para trás, e deixa a corrida no ritmo do passo do NPC. A distância que cada um anda fica em `*이동범위` no `.npc`. Arquivo novo em `data/` também entra em `data_manifest.txt` e em `src/lib/town-animals-manifest.ts` do site.

## Bênção da Ajudante

Regras em `rsBeginnerBuff_*` (`SrcServer/OnSever.cpp`), uma vez por dia. EXP +50% por 60 min no primeiro dia, +75% por 120 min no segundo seguido e +100% por 180 min do terceiro em diante. A tabela `BeginnerBuffRanges` vai do nível 1 ao 200.

A caixa de fala do jogo corta o texto a cada 36 letras; `rsNpcSpeech_Wrap` completa cada linha com espaços para a quebra cair entre palavras.
