# Evento do beta

Este é o evento de drop e presentes. Para liberar asas, auras, montarias, pets e aging a todos, veja `beta-aberto.md`.

**Desligado por padrão desde 30/12/2026** (`ligado 0`), a pedido do Paulo. O GM pode ligar de novo, e aí fica até ele encerrar. Só o servidor muda: o programa do jogo é o mesmo.

| O quê | Quanto |
|---|---|
| EXP dos monstros | sem bônus desde 29/12/2026 (`exp 100`): fica só o ritmo normal (`aventura.md`). EXP a mais por horário, só na Hora da EXP (`fixedevents.md`) |
| Drop dos monstros | 300%: o triplo de sorteios (no máximo 20 a mais por monstro), e o triplo da chance dos itens extras, trajes e especialidades do mapa. O ouro que cai entra junto |
| Ouro | 10.000.000, uma vez por conta, no Distribuidor de Itens. Antes do nível 20 a bolsa não comporta tudo: o saco espera lá |
| Gemas | 30.000 por conta, direto no saldo. Quem já tinha recebido os 10.000 do começo ganha os 20.000 que faltam, uma vez, ao entrar no jogo |
| HP e MP máximos | +100, e +5 por nível |
| Recuperação | 3% do HP e do MP a cada 6 segundos (fora do castelo e só para quem está vivo) |
| Poções da Loja | Presa de Vampiro e Recarga de Mana valem para todos, ao acertar monstros |

Não entram, porque precisam de um programa novo do jogo: Redução de Mana, Redução de Vigor e o bicho da Fênix (a EXP e o drop
dela já estão nos números do evento). Dá para comprar essas na Loja com as gemas do evento. A EXP de missão, selo e contrato não muda.

## Ligar e encerrar

- Painel GM > Eventos, ou no chat, com a conta de `*GM_ACCOUNT`: `/beta_ligar` e `/beta_encerrar`. Vale na hora, com aviso para todos.
- `/beta` mostra a qualquer jogador se está ligado.
- Os números estão em `Beta.txt` (ao lado do server.exe, relido a cada minuto). A linha `ligado` só vale enquanto o GM não usou os
  comandos: depois manda o `BetaEstado.txt`. Sem o `Beta.txt` não há evento.

## Fim do beta

- `BetaTesters.txt` guarda `conta;data;personagem` de cada conta que entrou com o evento ligado, para o presente de beta tester.
- Ele e o `BetaEstado.txt` ficam **fora** da pasta `DataServer`: limpar as contas não apaga a lista nem religa o evento. Quem fizer a
  limpeza deve encerrar o evento antes e não tocar nesses dois arquivos.
- As marcas de quem já ganhou ouro e gemas ficam em `DataServer\Beta`. A das gemas guarda o total recebido: aumentar o `gemas_conta` do
  `Beta.txt` dá a diferença a cada conta.

## Por dentro

`SrcServer/Beta.cpp`. O HP e o MP vão na mensagem da bênção das Ajudantes (`smTRANSCODE_BEGINNER_BUFF`), somados à bênção que o
jogador tiver; por isso o ícone é o dela. A página recebe `#PTDAILY|BETA|ligado|exp|drop`.
