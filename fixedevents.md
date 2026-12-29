# Eventos fixos

Só o servidor muda. Os horários são de Brasília, qualquer que seja o relógio da VPS.

| Evento | Quando | Bônus |
|---|---|---|
| Hora da EXP | todo dia, 12h às 13h e 20h às 21h | EXP +50%, sempre ligado |
| Tarde do Drop | sábado, 15h às 17h | chance de drop +50% (um item extra), só com a linha `*FIXED_EVENTS` no `server.ini` |

- O bônus soma com a Poção de EXP e com o `*EVENT_EXPUP` antigo, se estiver ligado.
- O jogo avisa no chat 10 minutos antes de cada evento e quando ele começa (o mesmo aviso de anúncio do servidor).
- Para mudar dias ou horários, edite a tabela `Events[]` no topo de `SrcServer/FixedEvents.cpp` e recompile.
- O texto `EVENTO-UP-2` no server.exe diz ao atualizador (`tools/testes/atualizar.sh`) que ele tem estes horários.
- O Domingão da EXP saiu em 29/12/2026: o domingo tem os mesmos dois horários dos outros dias.
- Na VPS: `tools/testes/atualizar.sh` leva o server.exe e o `Beta.txt`, desliga o `*EVENT_EXPUP` se houver e confere os sistemas.
