# Grupo e busca de grupo

`SrcServer/Grupo.cpp` (servidor) e `grupo.js` (site). O grupo em si é o do jogo (`PartySever.cpp`): páginas antigas e
novas jogam no mesmo grupo.

- **Meu grupo**: convidar pelo nome de qualquer lugar, vida de cada membro, passar a liderança, tirar, sair, desfazer.
  Um membro que não é líder indica alguém, e o líder decide.
- **Procurar**: anúncios de grupo com objetivo, faixa de nível e recado. O anúncio fica 1 hora no ar. O líder escolhe se
  quem pede entra direto ou espera a resposta.
- **Amigos**: a lista fica na conta, uma por personagem, e mostra quem está no jogo.
- **Perto de mim**: quem está por perto e sem grupo.

Convites e pedidos valem 60 segundos. A diferença de nível é a mesma do jogo: menos de 15.
Os comandos e as linhas `#PTDAILY|GP|` e `#PTDAILY|AM|` estão no começo de `Grupo.cpp`.

Dois do grupo que usam skill juntos em um chefe fazem um Elo: `elos.md`.

## O monstro conta para o grupo todo

Quando alguém do grupo derruba um monstro, ele conta também para os outros membros que estão **no mesmo mapa e perto**, com a mesma distância da EXP do grupo (`Grupo_OnKill`, chamado depois dos créditos de quem matou em `OnSever.cpp`):

- missões do dia, contratos (monstro comum e chefe) e Lembranças;
- Jornada: só o monstro comum. O chefe já tinha a regra dele (`jornada.md`).

Continua só de quem matou: drops, asas, pets, clã e Ordem.

## Os buffs do grupo

Quem recebe é o servidor que decide (`Classes_Group`, em `Classes.cpp`, e `rsRecvProcessSkill`, em `OnSever.cpp`): todos os
membros vivos, no mesmo mapa e a até 700 de distância. Vale usar em si mesmo ou clicando em alguém.

| Buff | Classe | Para o grupo |
|---|---|---|
| Enchant Weapon | Mago | inteiro |
| Zenith | Mago | metade |
| Virtual Life | Sacerdotisa | inteiro |
| Grand Healing | Sacerdotisa | inteiro |
| Holy Valor | Cavaleiro | inteiro |
| Triumph of Valhalla, Hall of Valhalla | Atalanta | metade |
| Force of Nature | Arqueira | metade |
| Power Enhancement | Mecânico | metade |
| Alas, Advent Migal, Advent Midranda, Hard Training | classes novas | metade |

- Force of Nature e Hall of Valhalla continuam valendo também para quem está bem perto, mesmo fora do grupo.
- Usar de novo renova o tempo. Em grupo, quem lança pode usar antes de acabar, para quem chegou depois.
- Um buff menor nunca tira um maior do mesmo tipo, e o próprio vale mais que a metade de outro.
- Dois buffs de ataque não somam: conta o maior (`classes.md`).
- Os de metade do jogo (`sinbaram/GroupBuff.h`) só entram com lugar sobrando na barra de 10 buffs: os últimos ficam para os próprios.
