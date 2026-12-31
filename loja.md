# Loja (Item Shop) com gemas

Versão de teste, **sem dinheiro de verdade**: as gemas são dadas pelo GM. O Pix entra depois.

- **Plumas** (aba Plumas, a pedido do dono em 27/12/2026): `PLUMA<n>` entrega n Plumas direto na asa do personagem que compra (ou do que recebe o presente), sem passar pelo Distribuidor. 20 por 390, 60 por 990, 150 por 2190 e 400 por 4990 gemas. É o único produto que dá atributo permanente; o que ele faz está em `asas.md`.
- **Valor da gema: R$ 1 = 100 gemas.** Base: preço da loja oficial brasileira (Zenit, Z$ 1.000 = R$ 1) dividido por 10. Preço de venda = base x 2 (minutos, horas e 1 dia), x 1,5 (7 dias e materiais) ou x 1,3 (30 dias), a pedido do dono (22/12/2026: "tá muito barato"). Preço nosso, sem base oficial: montarias (R$ 25 a 99), trajes permanentes (R$ 39 e 45) e VIP (R$ 9,90, 19,90 e 29,90 por 30 dias: `vip.md`). Desde 31/12/2026 todo preço é múltiplo de 10, as tinturas de cabelo saíram da Loja (pedido do dono) e as abas são as de `TABS` no `loja.js`. Fontes: https://zenit.games/priston/loja/creditos.php e https://zenit.games/priston/loja/index.php
- Cada **conta** tem um saldo de gemas (vale para todos os personagens dela).
- A janela **Loja** abre pela gema ◆ do Hub (site, `loja.js`). As abas e a ordem delas estão em `TABS` do `loja.js`.
- Comprou: o item vai para o **Distribuidor de Itens** da cidade e as gemas saem do saldo. Se o Distribuidor estiver cheio, nada é cobrado.
- No chat: `/gemas` mostra o saldo.
- Conta de GM (`*GM_ACCOUNT`): o saldo é sempre o máximo (10.000.000), gaste o que gastar.
- GM: `/dargemas <conta> <quantidade>` dá gemas (número negativo tira). Funciona com a conta desligada. No lugar da conta: `.` é a própria conta do GM e `@Personagem` a conta de quem está online com esse nome.

## Catálogo: `Loja.txt` (ao lado do server.exe)

```
Montarias|SP180|2500|Cavalo
Trajes|DA132|220|Traje de Festa (armadura masculina)
Premium|BI113|80|Poção de EXP +30% (1 dia)
```

`aba|CÓDIGO|preço em gemas|nome`. CÓDIGO = item de `GameServer\OpenItem`. O nome é o que a janela mostra. A ordem das linhas é a da janela. Não edite o arquivo: ele sai de `scripts/loja/gerar.py` do projeto do site. Prazo e corte no fim do nome (`(7 dias)`, `(robe feminino)`) viram opções de um cartão só. Na compra o servidor confere o número e o código do item; se o arquivo mudou com a janela aberta, ele recusa e pede para abrir a Loja de novo. Mudanças valem na hora, sem reiniciar. Codificação UTF-8. Não use `|` nem `;` no nome.

Regra do dono: visual e conforto, nada que aumente o dano. **Exceção pedida pelo dono em 22/12/2026:** cada traje do espaço de traje (códigos CA) dá um bônus leve, que não vale no Torneio dos Campeões (mapa 83) e vale em todo o resto, Bless Castle incluído. São cinco tipos, com 20 + nível do personagem onde diz "por nível":

| Bônus | O que dá |
|---|---|
| Vigor | Vida por nível, regeneração de vida +1 |
| Guarda | Defesa por nível, absorção +2 |
| Mira | Precisão por nível, absorção +1 |
| Viagem | Velocidade +1, regeneração +1 de vida, mana e vigor |
| Magia | Mana por nível, regeneração de mana +2 |

**Raridade (pedido do dono, 22/12/2026).** O bônus acima é o do Comum. "Por nível" vale (20 + nível) x 1, x 1,5 e x 2, e cada outro número ganha +1 e +2:

| Tipo | Preço permanente | Visuais que caem | Onde cai (chance em `TrajesDrop.txt`) |
|---|---|---|---|
| Comum | 3900 | Escolar, Natal, Hopy, Natal Verde, três Hanbok | chefes dos mapas de nível 50+ (1 em 200), Zzangpy (1 em 100), Velho do Saco (1 em 100), Grandes Caçadas abaixo do nível 100 (1 em 50), Novo Jogo+ (1 em 500) |
| Raro | 4500 | Mecânico, Kung Fu, Quimono, Marinha, Selva, Tropa de Choque | chefes de masmorras de nível 100+ (1 em 150), masmorras do Novo Jogo+ (1 em 500) |
| Prime | 5900 | Casamento e os cinco estilo anime | chefes das quatro masmorras de nível 145 a 200 (campos 90 a 93, 1 em 200), Grandes Caçadas de nível 100+ (1 em 150), e um para cada campeão do Torneio, no corte da classe dele |

O corte do traje que cai é sorteado. O código é `SrcServer/TrajesDrop.cpp`. O Velho do Saco é o Santa Goblin, de hora em hora em Fore-2, Ruin-1, De-1 e ice1 (`GameServer/Field/*.spm`); os ajudantes dele não contam. O chefe do Desafio conta só nos três que dão prêmio por dia.

Os números e a lista de trajes de cada tipo ficam em `sinbaram/sinCostumeBonus.h` (o cliente soma em `SetItemToChar`); depois de mudar, rode `scripts/loja/gerar.py` do site, que lê as mesmas tabelas. O bônus vai pelo código do item, então vale para trajes já comprados, e conta mesmo com o traje escondido (tecla T). Os `GameServer/OpenItem/CA*.txt` continuam sem atributos. Os visuais do Passe não são itens e não dão bônus. Os trajes DA à venda são só os de festa (defesa 30). Cada visual tem quatro cortes (armadura ou robe, masculino ou feminino). Os outros trajes DA têm defesa de armadura. Na VPS: `tools/trajes/atualizar.sh`. Montaria só pela Loja, com uma exceção pedida pelo dono: o Cavalo também vem da quest dele (`montarias.md`).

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

Equipamentos, sheltoms, runas, minérios e ouro (são o que os jogadores vendem nas lojinhas), Vida Eterna, pergaminhos do Bless Castle, Gorro de Natal (cai de monstro), asas (vêm de conquistas, caçadas e, algumas, por gemas no Guarda-roupa: `asas.md`) e os trajes só do VIP. A aba **Lembranças** vende consumíveis curtos com a moeda grátis (`lembrancas.md`). A aba Mestres só termina na hora o amadurecimento do aging e o treino das habilidades: não sobe nível de aging nem dá pontos.
