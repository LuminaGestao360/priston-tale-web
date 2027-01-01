# Montarias

14 montarias, cada uma com o seu item (`SP180`, `SP184`, `SP187` a `SP198`). No chat, `/montar [nome]` e `/desmontar`. `/montar` sem nome volta para a última.

- **São uma coleção da conta** (escolha do dono, 01/01/2027): o item é usado uma vez, sai da bolsa e a montaria vale para sempre em todos os personagens. Enquanto não é usado, o item pode ser trocado e guardado no armazém, mas não monta. Clique direito nele abre a janela Montaria, que pede confirmação; clique direito no item de uma montaria que a conta já tem monta e desmonta.
- **Guardar**: `/montaria_guardar N` (`SrcServer/Cromas.cpp`). O servidor só aceita um item que esteja na lista dele, grava `DataServer\Cromas\NN\<conta>.montarias.txt` (um número, um bit por montaria) e só depois tira o item. Se a conta já tem a montaria, o item fica. O backup da VPS já leva a pasta `Cromas`.
- **Versões misturadas**: um servidor antigo não manda a linha `#PTDAILY|MC|M|bits`, e o jogo novo então aceita o item em qualquer uma das duas páginas da bolsa. Um jogo antigo ignora a linha.
- Tudo fica em `[project]/src/Mount.cpp`, uma linha por montaria na tabela `MountList`.
- **Atacar ou usar skill faz descer.** Os outros jogadores também veem assim.
- **Montado, a arma vai para as costas**, como na cidade (`smCHAR::Draw`, em `character.cpp`). O escudo, as garras e as braçadeiras ficam onde estão.
- **Montar sozinho**: depois de 3 s correndo e 8 s sem lutar, o jogo monta a escolhida. Vem ligado; desliga na janela Montaria. Quem desce de propósito só volta a montar sozinho depois de uma luta.
- **Não se vende nem se joga fora** (`Mount_KeepItem`): o ferreiro, as lojas dos NPCs, a lojinha do jogador e o chão recusam. A troca direta entre dois jogadores e o armazém continuam valendo.
- **Montado, correr não gasta vigor.**
- **Atalho**: Alt + X no computador e o botão da ferradura no celular montam e desmontam a montaria escolhida na janela Montaria (`montarias.js` no site; segurar o botão do celular abre a janela). A escolha vai com a conta. Sem montaria na coleção, e com um item na bolsa, ele abre a janela para guardar.
- Página e jogo: `Module._PtWeb_Mount(n)` monta (-1 desce, -2 a última, -3 alterna), `_PtWeb_MountPick(n)` escolhe sem montar, `_PtWeb_MountCroma(n, croma)` troca a cor, `_PtWeb_MountAuto(1)` liga o "montar sozinho", `Module.ptMount` = `{ riding, chosen, owned, bag, kept, cromas, bought }` (`owned` e `bag`, os itens na bolsa ainda não guardados, em bits; `kept` = o servidor tem a coleção), `Module.ptMountItem(n)` é chamada pelo clique direito no item e `Module.ptMountChanged()` avisa quando muda.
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

## Cromas

Cada montaria tem 7 cores além da original. Cada uma se compra com gemas na janela Montaria, vale para sempre e para todos os personagens da conta. Só mudam a aparência, e todos veem.
- **Preços**: linhas `croma N PREÇO` de `Montarias.txt` (lido de novo a cada 5 minutos): 500 gemas as cinco primeiras, 900 a Dourada, 1.500 a Estelar. Sem a linha, a cor não fica à venda.
- **Compra**: `SrcServer/Cromas.cpp`, comando `/croma_comprar MONTARIA CROMA`. O que a conta tem fica em `DataServer\Cromas`, e a compra entra no `DataServer\Loja\registro.txt`. O servidor troca pela cor original a que não foi comprada, antes de os outros verem.

- `MontariaPintura.cpp` pinta a textura na hora: `Coat` diz que cores de cada textura são pelo (a sela e a armadura ficam como são) e `Seven` as 7 cores de cada montaria. Nenhum arquivo de textura novo.
- No personagem fica a cor escolhida: `dwMount_Croma` em `record.h`, na ordem de `MountList`. **A ordem dos cromas e das montarias não pode mudar**, só crescer: o número é o que está gravado.
- Os outros sabem a cor por `bUpdateInfo[3]`. Quem está num jogo antigo vê a original.
- `python3 tools/montarias/previa.py <pasta> [<pasta do site>]` desenha todas com o mesmo código do jogo e refaz `montarias-artes.js`, os retratos da janela.

## Drop

Muito raro, além da Loja e das histórias: `SrcServer/MontariasDrop.cpp`, com as chances em `Montarias.txt` (lido de novo a cada 5 minutos). Um chefe comum solta em 1 de 1.500, um chefe que volta a toda hora em 1 de 4.000 e qualquer outro monstro em 1 de 400.000. Nada aumenta essas chances: nem evento, nem poção, nem pet. Quem está mais de 25 níveis acima do monstro não ganha. O nível do monstro diz qual montaria pode cair.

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

Troca o `server.exe` e põe o `Montarias.txt`, com cópia antes. Para sem mudar nada se houver alguém jogando. Se o servidor não abrir em 2 minutos, volta tudo sozinho.

Depois, o site precisa apontar para o commit novo (`GAME_COMMIT` e `GAME_BUILD`).
