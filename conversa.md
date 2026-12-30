# Chat por canais

`SrcServer/Conversa.cpp` (servidor), `PaginaChat.cpp` (jogo no navegador) e `chat.js` (site). Quem joga por uma página
antiga continua com o chat do jogo.

| Canal | Quem lê | Escrever direto |
| --- | --- | --- |
| Local | quem está perto | `/local texto` |
| Global | todo o servidor, 1 mensagem a cada 8 s | `/global texto` |
| Grupo | o grupo | `/grupo texto` |
| Clã | o clã | `/cla texto` |
| Troca | todo o servidor, 1 mensagem a cada 15 s | `/troca texto` |
| Sussurro | uma pessoa | `/s Nome texto`, `/r texto` responde |

- A página manda `/fala L|G|P|C|T texto` e `/fala S Nome texto` (até 160 letras).
- Contra spam: 6 mensagens em 8 s no total e o mesmo texto só depois de 60 s. GMs ficam de fora.
- `/silenciar Nome minutos` (GM) tira a fala de um jogador; 0 devolve. Fica em `DataServer\Silenciados.txt`.
- O GM visível aparece com `[GM]` no Global e na Troca.
- Cada jogador pode silenciar outro só para si, clicando no nome.
- `/diarias_dados` responde `#PTDAILY|CH|S|ligado;segundos do Global;segundos da Troca;letras`. É isso que liga o chat da página.

## Entre o jogo e a página

`Module._PtWeb_PageUi(bits)` diz quais janelas a página desenha (1 chat, 2 grupo, 4 clã, 8 missões). Com o bit ligado o jogo deixa
de desenhar a dele e entrega os dados: ver o começo de `PaginaChat.cpp`. `Module._PtWeb_LineChar(letra)` manda uma linha
ao servidor, uma letra cp1252 por vez e 0 no fim.
