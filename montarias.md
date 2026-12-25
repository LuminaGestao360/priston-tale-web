# Montarias

14 montarias, cada uma com o seu item (`SP180`, `SP184`, `SP187` a `SP198`). Clique direito no item monta e desmonta; no chat, `/montar [nome]` e `/desmontar`. `/montar` sem nome volta para a última.

- Tudo fica em `[project]/src/Mount.cpp`, uma linha por montaria na tabela `MountList`.
- **Atacar ou usar skill faz descer.** Os outros jogadores também veem assim.
- **Montado, correr não gasta vigor.**
- **Atalho**: Alt + X no computador e o botão da ferradura no celular montam e desmontam a montaria escolhida na janela Montaria (`montarias.js` no site; segurar o botão do celular abre a janela). A escolha vai com a conta. Só funciona com uma montaria no inventário.
- Página e jogo: `Module._PtWeb_Mount(n)` monta (-1 desce, -2 a última, -3 alterna), `_PtWeb_MountPick(n)` escolhe sem montar, `Module.ptMount` = `{ riding, chosen, owned }` (`owned` em bits) e `Module.ptMountChanged()` avisa quando muda.
- O modelo é lido aos pedaços (`modelload.h`): a primeira montada não para mais o jogo nem o som.
- O item ocupa 1 casa no inventário (antes 4). Ícones de 22x22 em `data/image/Sinimage/Items/Event/`.

## O que cada uma faz

Só conforto, pela regra do dono (`loja.md`): nada aumenta dano nem defesa.

| Montaria | Bônus de velocidade | Função |
|---|---|---|
| Cavalo | 100 | Galope: até +60 depois de 6 s correndo sem parar |
| Galinha | 80 | Parado, mana 3x mais rápida |
| Festival | 100 | Vida e mana 1,5x |
| Hopy | 100 | Mana 2x |
| Gelo | 110 | Gelo e lentidão não seguram |
| Tigre | 130 | +90 nos 3 primeiros segundos da corrida (volta em 10 s) |
| Dragão | 160 | Pousa de pé de qualquer altura |
| MTT | 140 | Com alguém do grupo na tela, vida e mana 2x |
| Porco | 100 | Corre mesmo acima do limite de peso |
| Coelho | 110 | +80 por 1 s a cada 3 s de corrida |
| Rena | 120 | Correndo, vida 3x |
| Moto | 150 | Acelera até +90 em 6 s |
| Tartaruga | 70 | Parado, vida 4x |
| Lobo | 130 | +60 à noite |

O jogo do jogador calcula a recuperação e a velocidade; o servidor não precisa saber da montaria.

## Efeitos

`data/Effect/Particle/Script/Montaria<Nome>.part` é o rastro de quem corre e `MontariaMontar.part` o brilho ao montar. São poucas partículas (por causa do celular) e no máximo 16 rastros na tela. Usam só texturas que o jogo já tinha.

## Como os números da tabela foram medidos

Cada arquivo `.smb` traz a animação de parado e a de corrida juntas. A tabela diz em que quadros cada uma começa e acaba.

- `Yaw` 2048: o modelo veio virado para trás em relação ao cavaleiro.
- `Scale`: 256 = tamanho do arquivo.
- `Stride`: chão que o pé cobre em um quadro da corrida, em décimos. A velocidade da animação sai daí, para o pé não escorregar.
- `SeatFront`, `SeatUp`, `szSeatBone`: dragão, porco e coelho não têm cavaleiro próprio e usam o do cavalo, preso a um osso das costas.

## O cavaleiro em cada classe

A animação de montado é uma só para todas as classes: os arquivos em `data/char/mount/rider/` mexem os ossos do corpo de quem monta (`SwapSkeleton`). Só os ossos que se mexem têm movimento gravado; os outros ficam na posição de descanso do corpo.

O esqueleto da Artista Marcial (`m8.smb`) guarda essa posição de outro jeito: medida a partir do chão, e não do osso de cima, e com a coxa esquerda presa à bacia em vez da coluna. A pé não aparece; montada, o corpo dela se rasgava em pedaços pela tela. `FindRests` e `SwapRests` acertam isso só enquanto ela está montada. As outras classes não passam por esse acerto.

## Quests do Cavalo, do Hopy e do Festival

Seis contratos em ordem (`201` a `206` em `Contratos.txt`), do nível 20 ao 30: Skadi, Jin, Caçador de Cobras, Owen, Celina e Skadi de novo. O último entrega `SP180`. Cada capítulo só aparece depois do anterior e só conta nos mapas indicados. Treze dos dezoito não são mais de matar: têm pegadas para seguir, pistas para juntar, lugares para defender e o nome do cavalo para escolher (`contratos.md` explica cada tipo). Os dois campos novos do arquivo estão explicados no topo dele.

O Hopy e o Festival seguem o mesmo modelo, a pedido do dono:

- **Hopy** (`211` a `216`, do nível 32 ao 40): Stella, Guarda das Jaulas, Longbo, Guarda de Navisko, Celina e Stella. O último entrega `SP189`.
- **Festival** (`221` a `226`, do nível 42 ao 50): Noa, Lost, Nadia, Guarda do Deserto, Ian e Noa. O último entrega `SP188`.

As três montarias continuam à venda na Loja. Para uma vir só da quest, tire a linha dela (`Montarias|SP180|...`) de `Loja.txt`. O Tratador de Montarias diz onde cada quest começa (`tratador.npc`).

## Atualizar a VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/montarias/atualizar.sh -o /root/montarias.sh && bash /root/montarias.sh
```

O script copia antes as contas e os personagens (`contas.tgz`) e tudo que troca para `/opt/priston/backup-montarias-<data>`. Se o servidor não abrir em 2 minutos, volta tudo sozinho. Para voltar depois, sem mexer nas contas:

```
bash /root/montarias.sh voltar
```

Depois, o site precisa apontar para o commit novo (`GAME_COMMIT` e `GAME_BUILD`).
