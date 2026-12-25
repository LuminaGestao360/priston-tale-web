# Prêmio por convidar amigos

Cada jogador tem um link em `/convidar`, no site. Quem cria a conta por ele fica ligado a quem convidou. O jogo dá o prêmio.

| Quem | Prêmio |
|---|---|
| O amigo, ao valer | 100 gemas, EXP +100% (1 h) e Fênix (3 h) |
| Quem convidou, a cada amigo que valer | o mesmo |
| 1 amigo | título Mensageiro |
| 5 amigos | título Embaixador e o pet Cuepy |
| 10 amigos | título Arauto do Multiverso e a montaria Galinha |

Para mudar: `Convites.txt`, ao lado do server.exe (relido a cada 5 minutos). A página `/convidar` repete estes prêmios em
`src/lib/invites.ts` do site: mude os dois.

## Quando um amigo vale

- Chegou ao **nível 30** e jogou em **5 dias diferentes**, com 10 minutos seguidos em cada um.
- **Mesma internet não vale, para nenhum dos dois** (regra do dono, 25/12/2026). Enquanto pelo menos metade dos dias dele vier
  de um endereço onde quem convidou também joga, o amigo não vale. É o caso da segunda conta da mesma pessoa; irmãos na
  mesma casa também caem aqui. Se ele passar a jogar mais de outra internet, começa a valer.
- O pet fica com o personagem que estiver no jogo na hora; o resto é da conta. Quem já tem o pet ganha uma estrela nele.
- Vale por conta: outro personagem não dá nada de novo.
- Não barra quem usa outra internet para a conta extra. `DataServer\Convites\registro.txt` mostra cada amigo e cada prêmio,
  com hora: é o lugar para olhar numa suspeita.
- Os dias só contam a partir da instalação, também para quem foi convidado antes.

## Por dentro

- `SrcServer/Convite.cpp` (marca `CONVITE-1`), uma vez por minuto, só para quem convidou ou foi convidado.
  `DataServer\Convites\<nn>\<conta>.txt` guarda os dias, os amigos e o que já foi pago. O endereço fica embaralhado (hash).
- Tudo é marcado como pago **antes** de entregar. Quem estava fora do jogo recebe ao entrar.
- `tools/contas/contas.py`, na VPS, fala com o site em `/api/public/convites`: traz `contas/convites.txt` e avisa quem já vale
  (`convites.nivel30_em`). Os que ficaram na mesma internet continuam sem marca no site.
- A ordem de instalar não importa: falte o que faltar, ninguém ganha e nada se perde.

## Instalar

Publicar o site; `tools/bloco/atualizar.sh` na VPS; e de novo `tools/contas/instalar.sh`, que troca o `contas.py`.
