# Loja (Item Shop) com gemas

Versão de teste, **sem dinheiro de verdade**: as gemas são dadas pelo GM. O Pix entra depois.

- Cada **conta** tem um saldo de gemas (vale para todos os personagens dela).
- A janela **Loja** abre pela gema ◆ do Hub (site, `loja.js`). Abas: Montarias, Trajes, Conforto.
- Comprou: o item vai para o **Distribuidor de Itens** da cidade e as gemas saem do saldo. Se o Distribuidor estiver cheio, nada é cobrado.
- No chat: `/gemas` mostra o saldo.
- GM: `/dargemas <conta> <quantidade>` dá gemas (número negativo tira). Funciona com a conta desligada.

## Catálogo: `Loja.txt` (ao lado do server.exe)

```
Montarias|SP180|1500|Cavalo
Trajes|DA132|1200|Traje de Festa (30 dias) modelo 1
Conforto|BI113|400|Poção EXP +30% (1 dia)
```

`aba|CÓDIGO|preço em gemas|nome`. CÓDIGO = item de `GameServer\OpenItem`. O nome é o que a janela mostra. A ordem das linhas é a da janela. Não edite o arquivo: ele sai de `scripts/loja/gerar.py` do projeto do site. Prazo e corte no fim do nome (`(7 dias)`, `(robe feminino)`) viram opções de um cartão só. Na compra o servidor confere o número e o código do item; se o arquivo mudou com a janela aberta, ele recusa e pede para abrir a Loja de novo. Mudanças valem na hora, sem reiniciar. Codificação UTF-8. Não use `|` nem `;` no nome.

Regra do dono: só visual e conforto (nada que aumente dano ou defesa). Por isso os trajes são os de festa (defesa 30) e os do espaço de traje (códigos CA), que ficaram **só visuais**: os atributos deles foram desligados em `GameServer/OpenItem/CA*.txt`. Cada visual tem quatro cortes (armadura ou robe, masculino ou feminino). Os outros trajes DA têm defesa de armadura. Na VPS: `tools/trajes/atualizar.sh`. Montaria só pela Loja, com uma exceção pedida pelo dono: o Cavalo também vem da quest dele (`montarias.md`).

## Onde fica salvo

- Saldo: `DataServer\Loja\<nn>\<conta>.txt` (um número).
- Registro: `DataServer\Loja\registro.txt`, uma linha por compra (`COMPRA conta=... personagem=... item=... preco=... saldo=...`) e por mudança do GM (`GM gm=... conta=... mudou=...`).

## Janela

A janela pede os dados junto com as missões (`/diarias_dados`): antes da linha das missões o servidor manda linhas `#PTDAILY|L|...` (formato no começo de `Loja.cpp`). Todas têm menos de 8 campos `|`, então a janela de missões as ignora. A compra é a janela digitando `/loja_comprar <número> <código>` no chat do jogo. Por isso o game.wasm não precisa mudar.

Código: `SrcServer/Loja.cpp` (`Loja_ChatCommand`, chamado em `RecvCommand` de `OnSever.cpp`) e `rsAddPostBoxItem` em `record.cpp`.

## Atualizar a VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/loja/atualizar.sh -o /root/loja.sh && bash /root/loja.sh
```

Baixa o server.exe da release `server64-latest` e o `Loja.txt`, faz backup em `/opt/priston/backup-loja-<data>` e, se a porta 10017 não abrir em 2 minutos, volta tudo sozinho. Só o catálogo, na hora e sem reiniciar: `bash /root/loja.sh catalogo` (se a VPS ainda não tem os trajes e o server.exe do `tools/noite/atualizar.sh`, ele roda esse pacote antes).

## Ainda não tem

- Pix (Mercado Pago pelo site) creditando gemas sozinho.
- Itens da Loja marcados como não trocáveis.
- Pacotes (vários itens numa compra) e promoções.
