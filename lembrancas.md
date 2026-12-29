# Lembranças e prêmios

Regra do dono (26/12/2026): o jogo não dá item shop de graça aos montes. Os prêmios pagam **Lembranças**, e com elas se compram alguns itens da Loja. O que é principal continua só com gemas (dinheiro).

## Como se ganha (`SrcServer/Oferenda.cpp`)

| Origem | Quanto | Limite por dia |
|---|---|---|
| Tempo online | 1 por minuto | 480 |
| Caça | mais 1 por minuto com abate | 240 |

Os dois automáticos param enquanto a conta tiver **30000** ou mais (carteira). Prêmios (missões, contratos, Jornada etc.) entram por cima. A loja que fica aberta com o dono desligado não conta. Para mudar sem compilar, ponha no `Oferenda.txt` as linhas `online N`, `caca N` e `carteira N`.

## O que se compra (aba Lembranças da `Loja.txt`)

Consumíveis curtos, cada um com limite por dia; a lista e os preços estão em `LEMB` no `scripts/loja/gerar.py` do site. Não dá para mandar de presente.

## Prêmios

Ficam de item shop, por serem raros: kit de boas-vindas, Oferenda do 7º dia, baú da semana (EXP +30%) e do mês (EXP +100%), Ouro de cada capítulo da Jornada (EXP +100%), Caixa dos Campeões e a criatura rara. Todo o resto virou Lembranças.

## VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/lembrancas/atualizar.sh -o /root/lembrancas.sh && bash /root/lembrancas.sh
```
