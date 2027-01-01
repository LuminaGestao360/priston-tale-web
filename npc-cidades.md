# NPCs das cidades

Quem fica onde, quando o dono pede para mudar um NPC de lugar. As posições ficam nos arquivos `GameServer/Field/village-2.ase.spc` (Ricarten) e `pilai.ase.spc` (Pillai).

| NPC | Lugar | Por quê |
|---|---|---|
| Sacerdote do Templo (Ricarten) | Alto da ponte estreita entre as torres azuis: x 970, z -18465, altura 431 | Pedido do dono: é o lugar mais bonito para casar |
| Sacerdote do Templo (Pillai) | Perto da fonte: x 1698, z 75247 | Não mudou |
| Ajudante Pria (Ricarten) | Ao lado do portão de saída: x 2300, z -15650, altura 156 | A bênção conta em tempo corrido, então o jogador pega na hora de ir caçar |
| Ajudante Pria (Pillai) | Perto do portão de saída: x 1907, z 73728 | Não mudou |
| Tratador de Montarias (Ricarten) | Fundo da praça ao lado do armazém: x 445, z -17020, altura 206 | Conta como ganhar o Cavalo pela missão e abre a Loja em Montarias |
| Vendedor do Beta (Ricarten e Pillai) | Ricarten: x 550, z -17020. Pillai: x 2318, z 75074 | Abre a janela com os sheltoms e as pedras de aging grátis (`beta-aberto.md`) |
| Cavalo, 2 galinhas e porco (Ricarten) | Na mesma praça, perto da grade, todos ao norte de z -17190 | Enfeite: andam em volta e respondem ao clique. Pedido do dono: deixar livre a passagem para a ponte |
| Lyra, Hopy, Kakoa e Lobo Dourado (Ricarten) | Canto de pedra entre a casa das sacadas e o obelisco, ao sul: Lyra em x 800, z -19250 | Pedido do dono, com print do lugar. O site guarda essa posição em `REFUGES` (`pets-historia.js`). Lugares em `tools/pets/npc_pets.py` |
| Caçador Owen (Ricarten) | Na calçada: x 2080, z -17860, altura 211 | Ficava dentro da árvore de Natal |
| Baldur, Cavaleiro Lendário, e a Quimera de Brasa (Ricarten) | Na frente da fonte: x 2455, z -16345 e x 2385, z -16315, altura 164,5 | Veterano de enfeite, nível 160, com asas e a fera ao lado |
| Nyra, Assassina Lendária, e a Loba das Sombras (Ricarten) | Ao lado do Baú: x 20, z -17130 e x 95, z -17115, altura 205,5 | Veterana de enfeite, nível 170, com asas e a fera ao lado |
| Aldren, Mago Lendário, e o Guardião de Gelo (Ricarten) | Perto do portão de saída, no canto aberto depois da árvore de Natal: x 2740, z -15610 e x 2830, z -15580, altura 155 | Veterano de enfeite, nível 190, com asas e a fera ao lado |
| Torvan, Lanceiro Lendário (Ricarten) | No arco do portão de saída, do lado de Pria: x 2170, z -15600, altura 155 | Veterano de nível 150, com o set Solaris |
| Ilara, Atalanta Lendária (Ricarten) | Praça oeste, de frente para a feirinha: x -100, z -17720, altura 205,5 | Veterana de nível 180, com o set Violeth |
| Kael, Lutador Lendário (Ricarten) | Praça leste, caminho da escadaria: x 2200, z -18050, altura 211,3 | Veterano de nível 200, com o set Eternal |
| Stella (Jardim da Liberdade) | Onde sempre esteve: x 1681, z -13908 | Não fazia nada; agora dá 5 missões (contratos 301 a 305, níveis 1 a 15) |
| Flautista Noa (Estrada do Vento, 1º mapa de Pillai) | Na chegada: x 1800, z 69780, altura 498 | O mapa não tinha NPC; dá 5 missões (contratos 311 a 315) |
| Feirinha: 7 mercadores em Ricarten, 3 em Pillai | Ver `feirinha.md` | Pedido do dono: a cidade parecer viva para quem chega |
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

## Veteranos lendários

Seis NPCs com corpo, armadura e arma de jogador, um para cada conjunto do 150 ao 200, para mostrar aos novatos aonde se chega. São NPCs comuns do mapa: não têm conta, não gastam conexão, não entram no contador de jogadores online e ninguém consegue atacá-los. Clicar mostra uma frase (`veterano-*.npc` e `veterana-*.npc`).

- **Corpo**: `tools/cidades/veteranos.py` junta a armadura e a cabeça do jogador com um esqueleto só da pose parada (`data/char/npc/veterano-*`, com cópia na pasta do servidor). Assim o celular não baixa o esqueleto completo da classe, de 14 a 34 MB. Trocar de armadura: a tabela `VETERANOS`, e rode de novo.
- **Venda** (pedido do Paulo, 31/12/2026): cada um vende o conjunto que veste (Torvan Solaris 150, Baldur Rubrion 160, Nyra Azuron 170, Ilara Violeth 180, Aldren Nocturne 190, Kael Eternal 200): as 11 armas, as duas armaduras, escudo, botas, luvas, braçadeira, orbe, amuleto e anel, pelo preço da ficha do item, sem bônus de classe. Para vestir continua valendo o nível.
- **Só com o beta aberto** (`beta-aberto.md`): encerrado o beta, eles ficam de vitrine e só falam. No jogo oficial esses conjuntos são o prêmio dos monstros e o que move o mercado entre jogadores (`drops.md`). A trava é `Vitrine_Closed` (`OnSever.cpp`), na lista e na compra; para vender sempre, tire-a. Marca no server.exe: `VITRINE-200`.
- **Balão** em cima da cabeça com o nome e o set: tabela `Sets` em `Feirinha.cpp`, na mesma ordem de `Veteranos.cpp`.
- **Arma, brilho e asas**: `[project]/src/Veteranos.cpp`, uma linha por veterano, pela pasta do modelo. O jogo põe a arma na mão quando ela termina de baixar. Precisa de programa novo no site; um programa antigo os mostra sem arma e sem asas.
- **Parados**: `*이동범위 0` no `.npc`, sem andar nem virar.
- **Lugares**: confira também o mapa de Natal (`village-2_xmas.smd`), que põe árvores perto do Baú e do portão.
- **Companheiros**: um para cada, com o modelo de um monstro, só como NPC: Quimera de Brasa (`Chimera/kimera_A`), Loba das Sombras (`Wolverin/Wolverin_A`) e Guardião de Gelo (`Sabertooth`). Companheiro novo entra em `Beasts` (`Veteranos.cpp`), para ficar sem o gorro de Natal.
- **Asas** (`asas.md`): Baldur com as de Fênix, Nyra com as do Corvo e Aldren com as de Cristal, todas com brilho 5.

## Bênção da Ajudante

Regras em `rsBeginnerBuff_*` (`SrcServer/OnSever.cpp`), uma vez por dia. EXP +50% por 60 min no primeiro dia, +75% por 120 min no segundo seguido e +100% por 180 min do terceiro em diante. A tabela `BeginnerBuffRanges` vai do nível 1 ao 200.

A caixa de fala do jogo corta o texto a cada 36 letras; `rsNpcSpeech_Wrap` completa cada linha com espaços para a quebra cair entre palavras.

## Guardas e moradores com função

Vinte NPCs que só falavam agora abrem os Contratos (`Contratos.txt`, NPCs 33 a 52, contratos 331 a 521). Nome e fala em português ficam em `GameServer/NPC/name/*.zhoon`.

- **Rondas**, uma vez por dia, cada uma no mapa que o guarda vigia, do nível 1 ao 100: os guardas de Ricarten (portão e jaulas), Pillai, Navisko, do deserto, do lago, da ponte, das duas cavernas, do Santuário Congelado, de Eura, dos trilhos e do Castelo. Dão 3% do nível em EXP e poções ou 1 Teleport Core.
- **Histórias de uma vez só**: Longbo (a estátua que sumiu), Nadia (o perdão), Lost (a vila) e Midranda (os generais traidores).

Os Guardas de Ricarten e de Pillai com `*계급`, Derik, Ray, Minuren e a Guia Ran ficaram como estavam: eles já fazem parte das missões antigas do jogo. O código de NPC 151 a 161 é dos Mestres das Ordens e o 181 a 191 é das estátuas do Espelho do mês. Quem põe os dois no mundo é o servidor, pelo `Ordem.txt` (`ordem.md`), sem mexer no `.spc` das cidades.

## Linhas depois do arquivo de nome

`*연결파일` manda o servidor ler também o arquivo do nome. Antes, o que vinha **depois** dessa linha era ignorado: por isso os NPCs 21 a 29 falavam e não abriam os Contratos, e 115 monstros (lista de itens depois do nome) não derrubavam nada. `smCharDecode` (`fileread.cpp`) agora volta e lê o resto. O texto `CONTRATOS-48` no server.exe diz aos atualizadores que ele tem isso e o limite novo de 48 NPCs e 128 contratos.

## Mestres de habilidade e troca de classe

- Verkan (Ricarten) e o Mestre de Pillai atendem **todas** as classes. Antes cada um só atendia as da sua cidade, e o outro abria nada.
- Na troca dos níveis 20, 40 e 60 o Mestre diz o que falta (`sinSkillMasterExplain`, `sinSubMain.cpp`): o nível, as habilidades sem nenhum ponto ou os itens da missão. Com tudo certo, manda tocar no botão. A fala sai na caixa dele, no chat e num aviso da página (`Module.ptNpcSay`, `autohunt.js` do site), porque a janela de habilidades cobre a caixa.
- O botão só vem com 1 ponto em cada habilidade já liberada. Clicar de novo em menos de 5 segundos também escondia o botão; agora isso só vale com missão em andamento, para não entregar duas vezes.

## Limpeza das lojas (2026-12-30)

- Lojas de poção sem tintura, rojão, "Unknown Key" e poções 105 (o jogo não tem).
- Saem do mapa (lista `FORA` do `npc_cidades.py`): Cuepy e Hopy Costumes, Molly's Disguises e a Garota do Evento.
- O Sheltom Peddler virou "Mercador de Runas": só runas e ferramentas de runa, todas com preço.
