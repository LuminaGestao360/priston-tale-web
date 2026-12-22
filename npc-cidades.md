# NPCs das cidades

Quem fica onde, quando o dono pede para mudar um NPC de lugar. As posições ficam nos arquivos `GameServer/Field/village-2.ase.spc` (Ricarten) e `pilai.ase.spc` (Pillai).

| NPC | Lugar | Por quê |
|---|---|---|
| Sacerdote do Templo (Ricarten) | Alto da ponte estreita entre as torres azuis: x 970, z -18465, altura 431 | Pedido do dono: é o lugar mais bonito para casar |
| Sacerdote do Templo (Pillai) | Perto da fonte: x 1698, z 75247 | Não mudou |
| Ajudante Pria (Ricarten) | Ao lado do portão de saída: x 2300, z -15650, altura 156 | A bênção conta em tempo corrido, então o jogador pega na hora de ir caçar |
| Ajudante Pria (Pillai) | Perto do portão de saída: x 1907, z 73728 | Não mudou |
| Lojas [TESTE] | Fora das duas cidades | Os itens estão na Loja (`npc-teste.md`) |

O casamento funciona em qualquer ponto de Ricarten ou Pillai: o servidor pede os dois na mesma cidade e perto um do outro, não perto do Sacerdote.

## Como mudar

- `tools/cidades/npc_cidades.py`: lista `LUGARES` (arquivo do NPC, x, z, altura, ângulo; 0 = virado para o sul). O lugar do Sacerdote vem de `tools/casamento/npc_casamento.py`.
- A altura não é corrigida pelo servidor: tire do relevo do mapa (`data/Field/Ricarten/village-2.smd`), e na ponte use a do piso de cima.
- VPS: `tools/cidades/atualizar.sh`. Ensaia numa cópia antes de parar o jogo e só reinicia se algo mudou.

## Bênção da Ajudante

Regras em `rsBeginnerBuff_*` (`SrcServer/OnSever.cpp`), uma vez por dia. EXP +50% por 60 min no primeiro dia, +75% por 120 min no segundo seguido e +100% por 180 min do terceiro em diante. A tabela `BeginnerBuffRanges` vai do nível 1 ao 200.

A caixa de fala do jogo corta o texto a cada 36 letras; `rsNpcSpeech_Wrap` completa cada linha com espaços para a quebra cair entre palavras.
