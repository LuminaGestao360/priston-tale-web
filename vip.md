# Passe do Viajante (VIP)

O VIP vende **conforto e visual**. Nunca dano, defesa, EXP, ouro, drop, nem vantagem em PvP, castelo, SOD ou torneio. Não entra no teto de 25% (não soma EXP nenhuma). O servidor decide e guarda a validade; o navegador só mostra.

## O que dá
Abas 2 e 3 do armazém, visuais de Passe e, no Atlas, viagem para cidade sem limite e 5 viagens por dia a mapa de caça sem gastar o Core (`atlas.md`).

## Regra que o servidor consulta (armazém, marca, trajes)
- `Vip_AbaLiberada( jogador , n )` (n = 2 ou 3; aba 1 é sempre livre): **sim** se a conta é GM (`*GM_ACCOUNT`, para sempre), ou o Passe não venceu, ou a aba avulsa `n` não venceu. Senão **não** (a aba fica só para retirada: nada é apagado).
- `Vip_Active( jogador )`: Passe ativo ou conta GM. É a pergunta para marca, cor do nome e trajes de Passe (próximo passo: o Guarda-roupa só mostra os visuais de Passe enquanto o Passe estiver ativo; nenhum traje é dado "para sempre").
- Código: `SrcServer/Vip.cpp`. O armazém só chama essas duas funções.

## Onde fica
`DataServer\Vip\<nn>\<conta>.txt`: `passe`, `aba2`, `aba3` (segundos UNIX, hora do servidor). Cada compra e cada mudança do GM entra no `DataServer\Loja\registro.txt`.

## Como se ganha
- **Loja** (`Loja.txt`, aba `Passe`, só gemas): `VIP7` (690), `VIP30` (1990), `ABA2` e `ABA3` (990, 30 dias cada). Comprar de novo **soma** dias depois do que resta. Não renova sozinho. Dá para dar de presente a um personagem online. Sem Lembranças.
- **Brinde jogando**: baú do mês das missões diárias = 3 dias; capítulo da Jornada dominado (Ouro) = 7 dias. Dias de brinde **nunca passam de 14 dias à frente de hoje**, para ninguém estocar e deixar de comprar. Quem já tem mais de 14 dias comprados não ganha dias extras.
- **GM**: `/darvip <conta> <dias>` ou `/darvip <conta> aba2|aba3 <dias>` (negativo tira).

## Jogador
- `/vip`: mostra o Passe e as abas e os dias que faltam. Avisa quando faltam 3 dias ou menos (ao abrir `/vip` ou a janela da Loja).
- A janela recebe `#PTDAILY|V|gm|diasPasse|diasAba2|diasAba3`.

## Fica de fora (por enquanto)
Marca ao lado do nome, trajes de Passe no Guarda-roupa (site/cliente) e o armazém em si (conversa "Criar 3 abas do armazém"). Pagamento com dinheiro de verdade: só quando o Paulo pedir.

## Na VPS
Compilar o server.exe (Actions), e acrescentar as linhas `Passe|...` ao `Loja.txt` (já estão em `[project]/dist/server/Loja.txt`).

## Visuais só do Passe (ligados)
`Vip.txt` traz três conjuntos: **Vampiro** (CA510, CA512, CA610, CA612), **Romântico** (CA518, CA520, CA618, CA620) e **Black Tie** (CA507, CA508, CA607, CA608). Eles saem da Loja (as versões de 7 e 30 dias) e só aparecem no Guarda-roupa com o Passe ativo. Quem já tem o item continua com ele. O `tools/armazem/atualizar.sh` acrescenta essas linhas no `Vip.txt` que já existe na VPS (sem apagar as suas) e tira os trajes da `Loja.txt`, mesmo que ela já tenha as abas do armazém.
