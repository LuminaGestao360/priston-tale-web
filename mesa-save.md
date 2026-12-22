# Salvar com itens na mesa de aging ou de mix

Um item posto na mesa de aging, mix, smelting, fabricação ou reset de mix sai da mochila. O jogo salva sozinho de tempos em tempos, e esse salvamento só levava a mochila. Se a aba do navegador fechava ou a conexão caía com o item na mesa, ele sumia.

## Como ficou

O salvamento agora leva uma cópia da mochila com os itens da mesa em espaços livres (`sinbaram/sinTableSave.h`, chamado por `SaveGameData` em `netplay.cpp`). Só a cópia salva muda: na tela, o item continua na mesa.

O salvamento espera meio segundo e tenta de novo em dois casos:
- O jogador apertou `+` e o servidor ainda não respondeu. Os itens podem já ter sido usados, e salvar agora poderia devolver um item gasto. A resposta do servidor salva sozinha.
- Não há espaço livre em nenhuma das duas mochilas. O último salvamento ainda tem o item.

O servidor continua conferindo cada item salvo com a lista dele, então um item que ele não reconhece não volta.

Só o programa do navegador muda. O `server.exe` não muda de comportamento.

## O que ainda pode se perder

Se a conexão cair depois de apertar `+` e antes de a resposta chegar, o servidor já usou os itens e o resultado não chega ao jogador. Já era assim. Resolver isso exige mudar o servidor.
