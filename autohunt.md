# Auto caça (auto up)

O personagem caça sozinho: ataca o monstro vivo mais perto, usa a skill do botão direito
(se houver uma e a opção estiver ligada) e toma poção do cinto (espaços 1 a 3) quando a vida
ou a mana caem abaixo do limite. Nunca ataca dentro da cidade e desliga sozinho quando o
personagem morre. Qualquer clique do jogador continua valendo: a auto caça só escolhe um
alvo quando o personagem está parado, sem alvo.

Código: `[project]/src/AutoHunt.cpp` e `AutoHunt.h`. É chamado uma vez por quadro em
`PlayPat3D` (`playmain.cpp`) e o comando de chat é lido em `SendChatMessageToServer`
(`netplay.cpp`). Só o cliente muda; o `server.exe` não precisa ser atualizado.

## Comandos no chat

| Comando | O que faz |
|---|---|
| `/auto` | liga ou desliga |
| `/auto on` / `/auto off` | liga / desliga |
| `/auto vida 50` | toma poção de vida abaixo de 50% (0 = nunca) |
| `/auto mana 30` | toma poção de mana abaixo de 30% (0 = nunca) |
| `/auto raio 640` | distância máxima para procurar monstros (64 = uma célula do mapa; 128 a 2048) |
| `/auto skill on` / `off` | usa a skill do botão direito / só ataque normal |

## Na página

- `Module._PtWeb_AutoHunt(n)`: 1 liga, 0 desliga, -1 alterna (para botões da página).
- `Module.ptAutoHunt` diz se está ligada, e `Module.ptAutoHuntChanged(on)`, se a página
  definir essa função, é chamada a cada mudança.
