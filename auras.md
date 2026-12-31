# Auras de Prestígio (parte do servidor)

O servidor decide quem tem aura e aplica o bônus. O navegador só desenha.

| Nº | Aura | Quem ganha | Duração | EXP / ouro |
|---|---|---|---|---|
| 1 | Gloria Eterna | Campeão da classe no Torneio | 30 dias | os do Torneio (não somam de novo) |
| 2 | Estrela da Classe | Melhor de cada classe em nível e EXP | até a meia-noite | 12% / 0 |
| 3 | Brasao do Castelo | Clã dono do Bless Castle | até mudar o dono | 12% / 5% |
| 4 | Chama do Sobrevivente | Clã nº 1 da última temporada de uma arena do SOD | até a próxima fechar (domingo, 21h) | 12% / 0 |
| 5 | Brasa do Sobrevivente | Clãs nº 2 e 3 dessa temporada | até a próxima fechar | 9% e 7% |
| 6 | Fulgor das Masmorras | Top 3 do dia nas Masmorras | todo o dia seguinte | os das Masmorras |
| 7 | Mestre do Jogo | Só as contas `*GM_ACCOUNT` do server.ini | até `/aura_gm off` | +1000% (11x) de EXP, ouro, itens e dano, fora do teto |
| 8 | Filho dos Deuses | Quem recebeu as quatro peças dos deuses e a armadura divina (`divinos.md`) | para sempre | nenhum: é só beleza |

## Auras da coleção

Para sempre, compradas com gemas ou achadas (`asas.md`, "A coleção"). EXP +3% (`colecao` no `Auras.txt`), uma vez só, por mais que o personagem tenha; não recebem brilho. São mais fracas que as conquistadas. Na ordem de exibição vêm depois das conquistadas e antes da Aura da Alma. No jogo vão como 18 a 22.

| Escolha | Aura | Gemas |
|---|---|---|
| 10 | Mandala dos Ciclos | 5900 |
| 11 | Anel do Eclipse | 4900 |
| 12 | Selo Arcano | 4900 |
| 13 | Selo Carmesim | 5900 |
| 14 | Estrela de Prata | 6900 |

## A Aura da Alma (a que evolui)

Pedido do dono (30/12/2026): auras que evoluem como as asas; as exclusivas continuam mais fortes e com visual único.

| Forma | Nome | Nível | Um passo (Plumas) | Lembranças para chegar | EXP |
|---|---|---|---|---|---|
| 1 | Aura de Folhas | 40 | 6 | nada (nasce sozinha) | 1% |
| 2 | Aura de Fada | 60 | 10 | 150 | 1% |
| 3 | Aura de Vento | 80 | 16 | 300 | 2% |
| 4 | Aura de Corvo | 100 | 24 | 500 | 2% |
| 5 | Aura de Cristal | 120 | 36 | 1000 | 3% |
| 6 | Aura da Maré | 145 | 60 | 2000 | 3% |
| 7 | Aura de Fênix | 170 | 100 | 4000 | 4% |
| 8 | Aura de Dragão | 200 | 200 | 6000 | 5% |

- São 5 passos por forma, pagos com as **mesmas Plumas da asa** (o jogador escolhe onde gastar; 2260 Plumas na aura toda). Não há moeda nova nem pacote novo na loja. Níveis, preço do passo e Lembranças (metade das da asa) saem das linhas `forma` e `pena` do `Asas.txt`; o EXP, da linha `alma` do `Auras.txt`. Esses números são do Claude.
- Nada falha nem se perde. É a última na ordem de exibição: quem tem uma aura conquistada mostra a conquistada, a não ser que escolha a Alma (`/asa_aura 9`). O EXP soma com o das outras, dentro do teto. O brilho não vale para ela (ela cresce pelos passos).
- Chat: `/asa_alma_passo`, `/asa_alma_evoluir`, `/asa_alma_forma N` (GM, 1 a 8). Fica em `DataServer\Asas\NN\<personagem>.alma`. Ao jogo vai como aura 10 a 17 (9 + forma), com os passos no lugar do brilho.
- Desenho: `Alma()` em `ptgfx_aura.cpp`, um tema por forma (o da asa da mesma forma). As conquistadas (1 a 6) ganharam por cima (`Exclusive()`) uma coluna de luz, estrelas em volta e um sinal próprio sobre a cabeça.

- Mostra-se **uma** aura: a Filho dos Deuses para quem a tem, depois a de menor número, ou a que o jogador escolher no Guarda-roupa. Ele também pode esconder a aura. Os bônus de todas as que ele tem somam, mostradas ou não. O **teto** (`Auras.txt`, 40%) vale para Torneio + Masmorras + auras juntos; os eventos semanais e a Mare ficam de fora.
- `Aura.cpp` mede tudo a cada 3 s, avisa o jogador quando ganha ou perde e anuncia nova Estrela da Classe. Nada é gravado por jogador: acabou a fonte, acabou a aura. `ligado 0` desliga tudo.
- **Estrela da Classe**: a cada minuto o servidor anota o melhor de cada classe entre os jogadores online (`DataServer\Auras\candidatos.txt`) e, à meia-noite, o melhor vira a estrela do dia (`estrelas.txt`). Limite conhecido: personagem que nunca ficou online depois desta versão não aparece. Na primeira vez, as estrelas saem 10 minutos depois de ligar o servidor.
- Chat: `/aura` mostra a aura e o bônus. `/auras_mapa` devolve `#PTAURA|-|` e `#PTAURA|personagem|aura|asas|brilho das asas|brilho da aura|bodas|par` (bodas 1 a 5 só quando o casal está junto, ver casamento.md; senão 0) dos jogadores do mesmo mapa (o jogo pede sozinho a cada 20 segundos e ao trocar de mapa).
- Código: `SrcServer/Aura.cpp`; ganchos em `OnSever.cpp` (EXP, ouro, chat, timer) e `Masmorras_Place` em `Masmorras.cpp`.
- A aura pode ser fortalecida (brilho 1 a 5, `asas.md`): +2% de EXP por nível (`brilho` no `Auras.txt`), dentro do teto; a do GM não muda, e a Filho dos Deuses só fica mais bonita.
- Os nomes são originais deste jogo. As asas estão em `asas.md`.
- Servidor novo precisa de recompilação e de `Auras.txt` na pasta do servidor.

## Aura do GM

- Vale para qualquer personagem das contas da linha `*GM_ACCOUNT <conta>` do server.ini (gm-account.md). Sem essa linha ninguém recebe, nem com `*GM_CHEATS`. Não precisa digitar senha de GM no jogo.
- `/aura_gm off` joga como jogador comum, `/aura_gm on` volta. A escolha fica guardada por conta.
- Os valores ficam na linha `gm` do Auras.txt (EXP, ouro, itens, dano).
- **Dano**: só contra monstros; não vale contra jogadores, no castelo nem no SOD. A regra do jogo que impede matar com um só golpe um monstro de nível maior é aplicada antes, então a aura multiplica o resultado dela.
- **EXP**: não vale em grupo, porque o EXP do grupo é dividido e o bônus iria para os jogadores.
- **Itens**: 11 vezes mais sorteios por monstro, no máximo 20 a mais (para um chefe não encher o mapa).
- **Rankings**: conta GM nunca entra, com a aura ligada ou não: Estrela da Classe, Masmorras (grupo com GM conta como treino), Honra do Torneio e pontos de clã do SOD. Para testar um ranking, use uma conta comum.

## O desenho no jogo

- `[project]/src/auravisual.cpp`: guarda quem usa aura no mapa e escolhe quem desenhar. São no máximo os 12 mais próximos, até 1000 unidades de distância; os 4 primeiros completos e os outros na versão leve. Quem está invisível ou morto não mostra aura.
- `[project]/src/ptgfx/ptgfx_aura.cpp`: as oito auras, desenhadas só por código (nenhum arquivo de imagem), numa única chamada de desenho por quadro. O círculo segue a inclinação do chão. Montado, a aura fica mais larga.
- Configurações do jogo > Clima > Auras: Sem auras, Leves (padrão no celular) ou Completas. Só muda o desenho; o bônus continua.
- `Module._PtWeb_AuraPreview(n)` mostra a aura n (1 a 8) no próprio personagem, só na tela dele; 0 volta ao que o servidor manda. Serve para conferir o desenho.
- `game.html?auratest` mostra todas na tela de login.
- Ordem de publicar: primeiro o servidor (VPS), depois o jogo novo no site. Com um servidor antigo o jogo novo funciona, só não mostra auras.
