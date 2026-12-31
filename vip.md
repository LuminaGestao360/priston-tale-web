# VIP (Bronze, Prata e Ouro)

O VIP vende **conforto, visual e um bônus pequeno de EXP** (escolha do dono em 31/12/2026). Nunca dano, defesa, ouro, drop, nem vantagem em PvP, castelo, SOD ou torneio. O servidor decide e guarda a validade; o navegador só mostra.

## Níveis (30 dias cada, só gemas)

| Vantagem | Bronze (990) | Prata (1990) | Ouro (2990) |
|---|---|---|---|
| EXP dos monstros (soma com poção ou pacote) | +5% | +10% | +15% |
| Armazém | aba 2 | abas 2 e 3 | abas 2 e 3 |
| Cidades no Atlas | sem limite | sem limite | sem limite |
| Caças sem Core por dia | 3 | 5 | 10 |
| Lembranças ganhas (online e caça) | +10% | +20% | +30% |
| Desconto na Loja em gemas (menos VIP e Plumas) | nenhum | 5% | 10% |
| Lojinha aberta com o dono fora | 4 dias (sem VIP: 3) | 5 dias | 7 dias |
| Visuais (Guarda-roupa) | nenhum | Black Tie | Black Tie, Romântico, Vampiro |

Os números estão em `Vip.cpp` (`Vip_ExpPct`, `Vip_LembPct`, `Vip_Desconto`, `Vip_LojinhaDias`), no `Atlas.cpp` (caças: `vip_cacas` do `Atlas.txt` é o da Prata; Bronze 3/5 disso, Ouro o dobro) e na tabela `VIP_PERKS` do `loja.js` do site: mude nos três.

## Regras
- Vale para todos os personagens da conta. Conta GM (`*GM_ACCOUNT`) é Ouro para sempre.
- **Um VIP por vez** (dono, 31/12/2026). O mesmo nível só se compra de novo nos últimos 3 dias (`VIP_RENEW_DAYS`); um maior pode a qualquer hora, e o que resta vira dias dele na proporção do preço (30 dias de Bronze = 10 de Ouro); um menor só depois que acabar. Vale para compra e presente (`Vip_CanBuy`). Não renova sozinho.
- Brinde ou `/darvip` de um nível menor que o ativo vira dias do ativo pela mesma conta.
- **Na tela**: selo "VIP Nível · dias" no alto (loja.js), aviso grande ao ativar, e uma coroa na cor do nível sobre a cabeça com um anel nos pés, que os outros veem (campo VIP do `#PTAURA`, desenhado em `ptgfx_aura.cpp` `VipMark`). Conta GM sem VIP comprado não ganha a coroa; com VIP comprado é tratada como jogador comum na janela.
- Quando acaba nada é apagado: as abas do armazém viram só retirada.
- O antigo Passe do Viajante (`passe` no arquivo, `VIP7`/`VIP30`) conta como Prata. `ABA2`/`ABA3` saíram da Loja; quem comprou continua com a aba até vencer.

## Como se ganha
- **Loja**, aba `VIP` (`Loja.txt`): `BRONZE30`, `PRATA30`, `OURO30`.
- **Brinde jogando** (é VIP Bronze): baú do mês das missões diárias = 3 dias; capítulo da Jornada dominado = 7 dias. Brinde nunca passa de 14 dias à frente de hoje.
- **GM**: `/darvip <conta> bronze|prata|ouro|aba2|aba3 <dias>` (sem nível é Prata; negativo tira).

## Onde fica
`DataServer\Vip\<nn>\<conta>.txt`: `bronze`, `prata`, `ouro`, `aba2`, `aba3` (segundos UNIX). Compras e mudanças do GM entram em `DataServer\Loja\registro.txt`. Os visuais de cada nível estão em `Vip.txt` (`traje CODIGO NIVEL`).

`/vip` no chat mostra o nível e os dias. A janela recebe `#PTDAILY|V|S|gm;nivel;diasBronze;diasPrata;diasOuro`.

## Na VPS
`tools/cidades/atualizar.sh` leva o `server.exe`, o `Loja.txt` e o `Vip.txt` (linhas em `tools/cidades/arquivos.txt`).
