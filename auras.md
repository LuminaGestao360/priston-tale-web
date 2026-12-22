# Auras de Prestígio (parte do servidor)

O servidor decide quem tem aura e aplica o bônus. O navegador só vai desenhar (parte visual: próxima etapa).

| Nº | Aura | Quem ganha | Duração | EXP / ouro |
|---|---|---|---|---|
| 1 | Gloria Eterna | Campeão da classe no Torneio | 30 dias | os do Torneio (não somam de novo) |
| 2 | Estrela da Classe | Melhor de cada classe em nível e EXP | até a meia-noite | 5% / 0 |
| 3 | Brasao do Castelo | Clã dono do Bless Castle | até mudar o dono | 5% / 3% |
| 4 | Chama do Sobrevivente | Clã nº 1 de uma arena do SOD | temporada | 5% / 0 |
| 5 | Brasa do Sobrevivente | Clãs nº 2 e 3 do SOD | temporada | 3% e 2% |
| 6 | Fulgor das Masmorras | Top 3 do dia das Masmorras | até a meia-noite | os das Masmorras |
| 7 | Mestre do Jogo | Só as contas `*GM_ACCOUNT` do server.ini | até `/aura_gm off` | +1000% (11x) de EXP, ouro, itens e dano, fora do teto |

- Mostra-se **uma** aura (a de menor número); os bônus somam. O **teto** (`Auras.txt`, 25%) vale para Torneio + Masmorras + auras juntos; os eventos semanais e a Mare ficam de fora.
- `Aura.cpp` mede tudo a cada 3 s, avisa o jogador quando ganha ou perde e anuncia nova Estrela da Classe. Nada é gravado por jogador: acabou a fonte, acabou a aura. `ligado 0` desliga tudo.
- **Estrela da Classe**: a cada minuto o servidor anota o melhor de cada classe entre os jogadores online (`DataServer\Auras\candidatos.txt`) e, à meia-noite, o melhor vira a estrela do dia (`estrelas.txt`). Limite conhecido: personagem que nunca ficou online depois desta versão não aparece. Na primeira vez, as estrelas saem 10 minutos depois de ligar o servidor.
- Chat: `/aura` mostra a aura e o bônus. `/auras_mapa` devolve `#PTAURA|-|` e `#PTAURA|personagem|número` dos jogadores do mesmo mapa (o cliente vai pedir, como `/titulos_mapa`).
- Código: `SrcServer/Aura.cpp`; ganchos em `OnSever.cpp` (EXP, ouro, chat, timer) e `Masmorras_Place` em `Masmorras.cpp`.
- Os nomes são originais deste jogo. O desenho de cada aura e as asas (cliente) vêm depois.
- Servidor novo precisa de recompilação e de `Auras.txt` na pasta do servidor.

## Aura do GM

- Vale para qualquer personagem das contas da linha `*GM_ACCOUNT <conta>` do server.ini (gm-account.md). Sem essa linha ninguém recebe, nem com `*GM_CHEATS`. Não precisa digitar senha de GM no jogo.
- `/aura_gm off` joga como jogador comum, `/aura_gm on` volta. A escolha fica guardada por conta.
- Os valores ficam na linha `gm` do Auras.txt (EXP, ouro, itens, dano).
- **Dano**: só contra monstros; não vale contra jogadores, no castelo nem no SOD. A regra do jogo que impede matar com um só golpe um monstro de nível maior é aplicada antes, então a aura multiplica o resultado dela.
- **EXP**: não vale em grupo, porque o EXP do grupo é dividido e o bônus iria para os jogadores.
- **Itens**: 11 vezes mais sorteios por monstro, no máximo 20 a mais (para um chefe não encher o mapa).
- **Rankings**: conta GM nunca entra, com a aura ligada ou não: Estrela da Classe, Masmorras (grupo com GM conta como treino), Honra do Torneio e pontos de clã do SOD. Para testar um ranking, use uma conta comum.
