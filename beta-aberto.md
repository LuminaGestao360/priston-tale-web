# Beta aberto

Pedido do Paulo em 01/01/2027: no beta, todo personagem experimenta tudo, para se encantar com o jogo e para todas as mecânicas serem testadas. A EXP, o nível, o drop e o ouro ficam como no jogo oficial. Ao final do beta as contas são zeradas. Não é o evento de `beta.md` (drop e presentes), e os dois ligam separados.

| O quê | Enquanto está ligado |
|---|---|
| Asas | As da coleção ficam emprestadas. Evoluir, colocar penas, engaste e brilho não custam nada, mas ainda pedem o nível e as dez penas. As exclusivas, ganhas por feitos, não são emprestadas |
| Auras | As da coleção ficam emprestadas, sem bônus de EXP. A Aura da Alma evolui de graça, com o nível pedido |
| Montarias e cores | Todas, sem item. A coleção da conta não muda (`montarias.md`) |
| Pets | Todos emprestados, e cuidar deles é grátis. Os dragões vêm depois que o personagem tem o seu |
| Loja | As abas da linha `gratis` custam 0 (Trajes, Oficina e Redistribuição), sem presentear |
| Sheltoms e pedras | O Vendedor do Beta (Ricarten e Pillai) e o botão "Pegar grátis" da mesa de aging |
| Aging | A tabela `beta` de `Aging.txt`: 0% de falha até +10, 10% até +15, 25% até +20, 40% até +25 |

Poções de EXP e efeitos continuam pagos: a premiação do Top Level é para quem sobe na raça. O que sai de graça não vale ouro em NPC (`BetaAberto_FreeDoc`).

## Ligar e encerrar

- Painel GM > Eventos, ou no chat com a conta de `*GM_ACCOUNT`: `/beta_aberto_ligar` e `/beta_aberto_encerrar`. Vale na hora.
- `BetaAberto.txt` (relido a cada minuto) diz como nasce (`ligado 1`) e as abas grátis. Depois que o GM usa um comando, manda o `BetaAbertoEstado.txt`. Sem o `BetaAberto.txt` não há beta aberto.
- Ao encerrar, tudo o que foi emprestado volta. Os pets emprestados somem com o que cresceram. Nada emprestado é gravado como da conta.

## Tabela de aging

- `Aging.txt`: `oficial` (sem pedra), `oficial_pedra` e `beta`, 25 números cada, a chance de falhar de +0 a +24. Uma linha incompleta não muda nada. Sem o arquivo vale a do programa.
- Cada tentativa é contada em `AgingTentativas.txt`, separada por tabela. `/beta_aging` mostra o resumo, para regular a oficial.

## Por dentro

- Servidor: `BetaAberto.cpp`. Quem empresta é cada sistema: `Asas.cpp`, `Aura.cpp`, `Pets.cpp`, `Cromas.cpp` e `Loja.cpp` perguntam `BetaAberto_On()`. O aging passa por `Aging_Fail` e `Aging_Result` em `sinTrade.cpp`. O vetor `AgingOkPercent` não pode mudar: entra numa conta de conferência.
- Página: `beta-aberto.js` no site (janela de boas-vindas e vendedor). O programa do jogo (game.wasm) não muda.
- NPC: `vendedor-beta.npc`, número 60, lugares em `tools/cidades/npc_cidades.py`.
- VPS: vai com `tools/cidades/arquivos.txt` (marca `BETA-ABERTO-1`).
- Falta fazer: o programa que zera as contas ao final.
