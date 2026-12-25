# Itens Divinos e o Caminho dos Deuses

O topo dos itens, com o tema de quatro deuses. Só se conquistam jogando: não caem, não se compram, não se vendem.
Cada classe veste a cor do deus que a protege, sobre o mesmo ouro. As armas são dos quatro juntos, a Coalizão.

| Deus | Cor | Guarda as classes | Prova | Peça |
| --- | --- | --- | --- | --- |
| Migal, a coragem | vermelho | Lutador, Atalanta, Assassina | ajudar a derrubar chefes (capítulo 9 em diante): 5, 15, 40 | Manoplas `DG180` |
| Midranda, o canto | azul da noite | Mecânico, Cavaleiro, Xamã | capítulos da Jornada com Ouro: 3, 6, 10 | Bracelete `OA280` |
| Muspell, o rosto | azul de gelo | Arqueira, Mago, Artista Marcial | vigílias, uma por dia, de 300 monstros (capítulo 9 em diante): 5, 12, 25 | Botas `DB180` |
| Ramiel, o nome | verde | Pikeman, Sacerdotisa | pontos em Desafios das masmorras: 5, 20, 50 | Anel `OR180` |

## O caminho
- Abre quando o personagem conclui o capítulo 12 da Jornada. Cada prova tem três juramentos, doze ao todo.
- Os três juramentos de um deus dão a peça dele.
- Os três do deus que guarda a classe, mais o primeiro de cada um dos outros, dão a Armadura `DA317` ou o Roupão `DA417`.
- Os doze dão uma arma da Coalizão, à escolha entre as da classe (`WA180` a `WV180`, `WS280`), com o Escudo `DS180` ou o Orbe
  `OM180` nas classes que usam.
- Cada prêmio sai uma vez por personagem, já com a especialização da classe, e só ele pode retirar no Distribuidor.
- Um Desafio vale 1 ponto, ou 3 com alguém pelo menos 20 níveis abaixo no grupo. Treino só conta nesse segundo caso.
- Juramento cumprido nunca se perde. Os capítulos com Ouro que ele já tinha contam.
- O servidor inteiro é avisado quando alguém abre o caminho, cumpre a prova de um deus e recebe um presente. O deus aparece
  atrás do personagem por 12 segundos, para todos no mapa. Quando é a Coalizão, aparecem os quatro em volta.
- Títulos: "Protegido de (deus)" com a armadura e "Escolhido dos Deuses" com os doze juramentos.
- Aura "Filho dos Deuses" (`auras.md`, número 8) para quem recebeu as cinco peças do set, as quatro dos deuses e a armadura. É para sempre, todos no mapa veem e não dá força nenhuma. Acende sozinha; no Guarda-roupa dá para esconder ou escolher outra. `Divino_SetDone` em `Divino.cpp`, `SonOfGods` em `ptgfx_aura.cpp`.

Os números ficam em `Divino.txt`, ao lado do `server.exe`, relido a cada 5 minutos.

## Os itens
- Nível 200. Números do set Eterno com 8% a mais em ataque, acerto, defesa, vida, mana e vigor, e 5% na absorção (`MAIS` e
  `ABSORVE` em `gerar.py`). É uma proposta: quem cuida do equilíbrio pode mudar.
- Presos à conta: não se vendem, não caem, não se trocam, não vão à loja pessoal nem à mistura. O armazém aceita.
- No aging pedem as pedras do Eterno e ganham o mesmo por nível (`sinGear200Tier`). A falha tira níveis e nunca quebra o item, em qualquer nível (`sinDivino_Is` em `cAGING::AgingItem`).
- Cada peça vale também como peça do set Eterno: trocar uma por uma nunca perde efeito de conjunto. Com arma, armadura,
  manoplas, botas, bracelete e anel divinos soma ainda "[Os Quatro Deuses]" (`sinSetParts` em `sinInvenTory.cpp`).
- O `/DeckMeOut!` e o `/MakeMeTester` de GM no nível 200 escolhem os divinos, por serem os de número mais alto.

## GM
`/divino_gm_abrir` abre o caminho, `/divino_gm_jurar N` cumpre o próximo juramento do deus N (1 Migal, 2 Midranda, 3 Muspell,
4 Ramiel), `/divino_gm_deus N` só mostra o deus (0: os quatro) e `/divino_gm_zerar` recomeça. Um GM não é anunciado.
`/@get DA317` cria um item.

## De onde vem
- As armas, o escudo, o orbe e as peças são as do Eterno repintadas: as da Coalizão levam as cores dos quatro deuses.
- Os quatro deuses são modelos que já estavam em `data/Effect/AssaEffect`; só Muspell aparecia, na Sacerdotisa.
- O corpo `045` das 11 classes é o `025` (Armadura Mágica, `DA126`), que já estava nos arquivos, com as texturas repintadas.
- Tudo é refeito por `python3 -I tools/divinos/gerar.py ../eternalpriston`: corpos, texturas, item no chão, ícone, fichas,
  `tools/divinos/arquivos.txt` (somas para a VPS) e `src/lib/divinos-manifest.ts` do site. A paleta de cada deus está no
  começo do arquivo. Não edite os arquivos gerados à mão.
- As texturas `dv...` têm nome do mesmo tamanho do original, porque o `.inx` e o `.smd` guardam o nome em campo fixo.

## No código
- `playmodel.h`: a linha `X045.ini` em cada tabela de corpos (as normais e as do modo cômico); `ARMOR_FILE_MAX` é 75.
- `playsub.cpp`, `NewArmorModel`: o número 17 (`0x5000`) veste o corpo 045.
- `playsub.cpp`, `ArmorIndexOfCode`: a conta antiga de número para corpo vai só até a entrada 53. Antes, os trajes de praia
  femininos (`DA155`, `DA255`) passavam disso e apareciam como a Armadura Mágica.
- `sinbaram/sinItem_Divino.h` e `sinDivino.h`: os 19 itens e a lista dos presos. Cliente e servidor precisam da mesma lista.
- `sinItem.cpp`, `cITEM::Init`: a contagem das listas de itens presos parava cedo quando uma era mais longa; corrigido.
- `SrcServer/Divino.cpp`: contas, prêmios e avisos. Chamado por `Jornada.cpp` (monstros e chefes) e `Masmorras.cpp`.
  Guarda `DataServer\Divino\NN\<personagem>.txt`.
- `HoEffectType_Deus` (`HoEffectManager.cpp`): o deus que aparece. Pedido pela linha `#PTDEUS|deus|personagem|segundos|quatro`.
- Janela no site: `divinos.js` e `divinos-artes.js`. A entrada no Menu só aparece depois que o caminho se abre.

## Publicar
1. Jogo e site como sempre (`site-build` pelo CI, `game-source.ts`, Publicar no Lovable).
2. Na VPS, depois de o CI montar o `server.exe` novo: `tools/divinos/atualizar.sh`.
