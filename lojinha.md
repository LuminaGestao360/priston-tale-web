# Lojinha dos jogadores

A loja pessoal que o jogador abre na cidade. Se ele sair do jogo com ela aberta, ela **continua vendendo por até 3 dias**.

## Como funciona para o jogador
1. Abre a loja normalmente, na cidade. Aparece o aviso de que ela fica aberta mesmo se ele sair.
2. Sai do jogo (fecha a aba, cai a internet, troca de personagem). O personagem continua no lugar, com o balão e os itens.
3. Outros jogadores compram do mesmo jeito de sempre.
4. Quando ele volta com aquele personagem, a loja fecha e uma janela mostra o que vendeu e o ouro recebido. O ouro já está na mochila.

A loja também fecha quando vende tudo ou quando passam os 3 dias. O que não vendeu nunca saiu da mochila do dono.

**Não vende com o dono offline:** poções e itens vestidos. Só vale na cidade. Se a venda faria o dono passar de 100 milhões de ouro, ela é recusada.

## Como é feito (`src/SrcServer/Lojinha.cpp`)
- O cliente manda a lista da loja ao servidor ao abrir (`smTRANSCODE_MYSHOP_ITEM` com `dwRecver` 0). Um servidor antigo ignora.
- Os itens são lidos do arquivo do personagem do dono, não da lista do cliente: ela só diz quais e o preço.
- A venda é gravada nos dois arquivos de personagem juntos, quando chega o primeiro salvamento do comprador já com o item. Se não chegar em 45 s, nada mudou em nenhum dos dois e o comprador é reconectado.
- `DataServer/Lojinhas/<personagem>.dat`: uma por loja. Sobrevive a reinício do servidor.
- `LogFile/Lojinha.log`: abertura, venda e fechamento. É o primeiro lugar para olhar numa reclamação.
- Limites no topo do arquivo: `LOJ_DAYS` 3, `LOJ_MAX` 300 lojas, 24 mais próximas por jogador.
- Página: `lojinha.js` no repositório do site, linhas `#PTDAILY|LJ|...` (formato no topo do `.cpp`).

## Falhas antigas corrigidas junto
- Venda com o dono online: não aceita comprar de si mesmo, preço zero, quantidade diferente da anunciada, nem repetir o mesmo pedido.
- O limite de 100 milhões do vendedor é conferido antes da venda.
- Fechar a janela da loja sempre avisa os outros: o balão não fica preso.
- Conta errada do limite de ouro até o nível 10.

## Instalar
`tools/noite/atualizar.sh` (comando único da VPS; confere a marca `#PTDAILY|LJ|` no `server.exe` e volta sozinho se não abrir). Depois, Publish no Lovable.
