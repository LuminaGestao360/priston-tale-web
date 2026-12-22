# Aging e Mix dos conjuntos do nivel 150 a 200

Codigo: `[project]/src/sinbaram/sinGear200.h` (tabelas, usado por sinTrade.cpp e sinSubMain.cpp). O cliente e o
servidor precisam ser do mesmo commit. Itens de nivel menor nao mudaram em nada.

## Aging

| Conjuntos | Dano por passo | Sheltons |
|---|---|---|
| Solaris, Rubrion (150, 160) | 1,5 vez o normal | tabela normal + 2 degraus (+25 = 12 Purus) |
| Azuron, Violeth (170, 180) | 2 vezes | + 3 degraus (+25 = 12 Veritas) |
| Nocturne, Eternal (190, 200) | 2,5 vezes | + 4 degraus (+25 = 12 Louver) |

- Dano total: +10 = 16/22/27, +20 = 48/64/80, +25 = 70/94/117 (o normal e 11/32/47).
- Defesa, absorcao, bloqueio, precisao e critico seguem a regra normal. Falha, quebra e preco tambem.
- O nivel pedido pelo item nao sobe com o aging.

Ordem dos sheltons: 1 Lucidy, 2 Sereno, 3 Fadeo, 4 Sparky, 5 Raident, 6 Transparo, 7 Murky, 8 Devine, 9 Celesto,
10 Mirage, 11 Inferna, 12 Enigma, 13 Bellum, 14 Ordo, 15 Gemma, 16 Purus, 17 Veritas, 18 Louver.
Mirage a Veritas caem nos mapas do Novo Jogo+. Louver so cai de chefe (Novo Jogo+ e masmorras).

## Mix (so aceita itens desses conjuntos; as receitas antigas continuam valendo)

| Receita | Armas | Armadura/robe | Escudo | Orbe | Bota, luva, bracelete |
|---|---|---|---|---|---|
| 2 Mirage 2 Inferna 1 Enigma | Dano +8% | Defesa +8%, HP +40 | Bloqueio +4%, Abs +1 | Defesa +8%, MP +40 | Defesa +8% |
| 2 Inferna 3 Enigma 1 Bellum | Critico +4%, Precisao +20% | | | | |
| 2 Enigma 2 Bellum 2 Ordo | Dano +11%, Precisao +15% | Abs +4, HP +60 | Bloqueio +5%, HP +40 | Abs +2, Regen MP +1 | Defesa +10%, HP +25 |
| 2 Bellum 3 Ordo 2 Gemma 1 Purus | Dano +14%, Critico +3% | | | | |
| 2 Ordo 3 Gemma 3 Purus 2 Veritas | Dano +16%, Critico +4%, Precisao +20% | Defesa +15%, Abs +6, HP +80 | Bloqueio +5%, Abs +2, HP +50 | Abs +3, Regen MP +1.2, HP +40 | Defesa +15%, HP +35 |
| 3 Gemma 3 Purus 3 Veritas 3 Louver | Dano +20%, Critico +5%, Precisao +25% | Defesa +20%, Abs +9, HP +120 | Bloqueio +6%, Abs +3, HP +70 | Abs +4, Regen MP +1.5, HP +60, MP +80 | Defesa +20%, HP +50 |

Um item recebe Aging ou Mix, nunca os dois. O melhor Mix fica abaixo de um aging +20.
