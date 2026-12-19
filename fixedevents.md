# Eventos fixos da semana (`*FIXED_EVENTS`)

Só o servidor muda. Ligue com a linha `*FIXED_EVENTS` no `server.ini` (sem a linha, tudo fica como estava). Horário do relógio do servidor (VPS).

| Evento | Quando | Bônus |
|---|---|---|
| Hora da EXP | segunda a sábado, 20h às 21h | EXP +50% |
| Domingão da EXP | domingo, 20h às 22h | EXP +100% |
| Tarde do Drop | sábado, 15h às 17h | chance de drop +50% (um item extra) |

- O bônus soma com a Poção de EXP e com o `*EVENT_EXPUP` antigo, se estiver ligado.
- O jogo avisa no chat 10 minutos antes de cada evento e quando ele começa (o mesmo aviso de anúncio do servidor).
- Para mudar dias ou horários, edite a tabela `Events[]` no topo de `SrcServer/FixedEvents.cpp` e recompile.
- Confira o fuso da VPS (`timedatectl`): se estiver em UTC, as 20h dela são 17h em Brasília.
