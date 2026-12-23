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
