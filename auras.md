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
