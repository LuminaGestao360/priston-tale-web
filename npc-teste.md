# NPCs de teste (lojas que vendem tudo)

**Desligados em 22/12/2026, a pedido do dono:** os itens estão na Loja. `tools/cidades/atualizar.sh` tira os NPCs e `tools/trajes/atualizar.sh` não os liga mais. Ficaram fora da Loja: poções comuns (vendidas pelas vendedoras das cidades), pergaminhos do Bless Castle (BC101 a BC116), peças de quebra-cabeça (PZ), comidas de evento, Vida Eterna (BI105) e os trajes DA com defesa de armadura.

Só para o período de teste. Em Ricarten (praça entre o Armazém e a Karina) e em Pillai (ao lado da fonte, perto do Newter) ficam 10 NPCs com o nome começando por **[TESTE]**. Cada um tem duas abas de loja (até 30 itens cada). Itens premium que não têm preço no jogo saem de graça; armas, armaduras e alguns visuais custam o preço normal (use `/GiveMeMoney!`).

| NPC | Aba 1 | Aba 2 |
|---|---|---|
| [TESTE] Pacotes e EXP | Pacotes Bronze/Prata/Ouro/Superior, poções de EXP, Third Eyes (30) | Vampiric, Mana Recharging, redução de mana/vigor, Phoenix, Gravity, Teleport Core, Rebirth, Eternal Life, Fatal Edge, Avert, Respec, Skill Master (30) |
| [TESTE] Pets e Status | Pets Terry/Nepsys/Io/Mute, pedras de atributo, pedras Blue/Red/Green (20) | Pergaminhos do Bless Castle (Athanasia, Deadly Edge, Might Stone...) e Boosters (18) |
| [TESTE] Montarias e Visual | As 14 montarias, Gorro de Natal, Soccer Ball, Bighead (17) | Hairtint (A a M) (13) |
| [TESTE] Fantasias | Fantasias de armadura (Party, Idas, Taless, Gaia, Iris, Beach...) (24) | Fantasias de robe (24) |
| [TESTE] Aging | Aging Stone, Super Aging, Aging Master A-F, Copper Ores, Mixture Reset, Jera/Nied/Gyfu/Teiwaz (16) | Sheltoms Lucidy a Ordo e Magic Sheltoms (23) |
| [TESTE] Mix e Força | Force Orbs e Magic Force Orbs (24) | Cristais de monstro, asas de missão, selos (30) |
| [TESTE] Runas e Receitas | Minérios, cristais de runa, receitas de arma (28) | Runas A e B (22) |
| [TESTE] Armaduras e Robes | Todas as armaduras (liberam o visual do guarda-roupa) (24) | Todos os robes (24) |
| [TESTE] Armas de Topo | As 3 melhores de cada tipo de arma (30) | Mais 2 de cada tipo e manoplas (25) |
| [TESTE] Acessórios de Topo | Botas, luvas e braceletes de topo (30) | Escudos, orbes, anéis e amuletos de topo (29) |

## Ligar e desligar (na VPS)

Ligar (também atualiza o server.exe para a última release `server64-latest`, que traz os itens de montaria):

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/npc-teste/npc-teste.sh -o /root/npc-teste.sh && bash /root/npc-teste.sh ligar
```

Desligar antes da abertura ao público:

```
bash /root/npc-teste.sh desligar
```

Pôr itens e server.exe novos sem os NPCs: `bash /root/npc-teste.sh atualizar`.

O script faz backup em `/opt/priston/backup-npcteste-<data>` (server.exe, SDL2.dll e os dois .spc) e, se a porta 10017 não abrir em 2 minutos, volta tudo sozinho.

## Como funciona

- As lojas são os arquivos `GameServer/NPC/teste-*.npc` (`*무기판매` = aba 1, `*방어구판매` = aba 2). O servidor só aceita códigos que existem na tabela de itens do jogo e no `OpenItem`; o script baixa para a VPS os arquivos de `OpenItem` que faltarem.
- Os NPCs entram nos arquivos das cidades `GameServer/Field/village-2.ase.spc` e `pilai.ase.spc` (100 registros de 504 bytes). `tools/npc-teste/npc_teste.py` acrescenta os registros nos espaços livres e, ao desligar, apaga só os que apontam para `teste-*.npc`. Os .spc do repositório não mudam.
- As posições foram escolhidas pelo relevo dos mapas (`village-2.smd`, `pilai.smd` e as versões de Natal): chão plano, sem casas nem árvores.
- Para mudar o que cada NPC vende, edite o `.npc` (codificação cp949) e rode `ligar` de novo (ele baixa os .npc outra vez).
