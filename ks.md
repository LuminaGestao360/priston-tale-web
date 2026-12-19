# Monstro com dono (fim do KS) — `*KS_PROTECT`

Liga no `server.ini` (desligado se a linha não existir):
```
*KS_PROTECT 20
```
- Quem acerta o monstro primeiro fica com ele. O grupo conta como um só (dono = líder do grupo).
- Outro jogador que bater nesse monstro não tira vida e recebe "Monstro caçado por outro jogador" (no máximo a cada 3 s).
- O monstro fica livre quando o dono passa 20 s sem acertar (o número da linha) ou sai do jogo.
- Se o monstro de outra pessoa está atacando você, você pode bater nele (o dono não muda).
- Livres para todos: chefes, cristais/invocações de jogador e tudo que não é monstro.
- Vale para golpe simples e para habilidades de área (os alvos de outro dono saem da lista antes do dano).
- Ainda não cobre: golpes das invocações (Wolverine, Elemental, cristal) em monstro de outro dono.

Código: `rsKS_CanHit` / `rsKS_FilterTargets` em `SrcServer/Svr_Damge.cpp`. Precisa compilar o server.exe (ver `gm-account.md`).
