# Loja (Item Shop) com gemas

Versão de teste, **sem dinheiro de verdade**: as gemas são dadas pelo GM. O Pix entra depois.

- **Valor da gema: R$ 1 = 100 gemas.** Os preços seguem a loja oficial brasileira (Zenit, Z$ 1.000 = R$ 1): preço oficial dividido por 10, arredondado. Montarias, trajes permanentes e Passe não existem lá: preço nosso (R$ 15 a 60, R$ 30 a 35, R$ 3 e 9). Fontes: https://zenit.games/priston/loja/creditos.php e https://zenit.games/priston/loja/index.php
- Cada **conta** tem um saldo de gemas (vale para todos os personagens dela).
- A janela **Loja** abre pela gema ◆ do Hub (site, `loja.js`). As abas e a ordem delas estão em `TABS` do `loja.js`.
- Comprou: o item vai para o **Distribuidor de Itens** da cidade e as gemas saem do saldo. Se o Distribuidor estiver cheio, nada é cobrado.
- No chat: `/gemas` mostra o saldo.
- GM: `/dargemas <conta> <quantidade>` dá gemas (número negativo tira). Funciona com a conta desligada.

## Catálogo: `Loja.txt` (ao lado do server.exe)

```
Montarias|SP180|1500|Cavalo
Trajes|DA132|170|Traje de Festa (armadura masculina)
Premium|BI113|40|Poção de EXP +30% (1 dia)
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

## De fora, de propósito

Equipamentos, sheltoms, runas, minérios e ouro (são o que os jogadores vendem nas lojinhas), Vida Eterna, pergaminhos do Bless Castle, Gorro de Natal (cai de monstro), asas (vêm de conquistas) e os trajes só do Passe. A aba Mestres só termina na hora o amadurecimento do aging e o treino das habilidades: não sobe nível de aging nem dá pontos.
