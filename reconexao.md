# Quedas em aparelho lento ("Reconnect Server", save sem resposta)

## O que acontecia

Com o jogo a 5 ou 6 quadros por segundo, o cliente mostrava "SaveGame TimeOut" e "Reconnect Server(Main)", com o
servidor respondendo normalmente. A thread de recepção (`smwsock.cpp`, `smTransRecvThreadProc`) entrega **um pacote por
`SendMessage`** e espera a resposta. No navegador, a thread principal só olhava essas mensagens nos `PeekMessage` do
quadro, então passava perto de um pacote por quadro. O servidor novo manda rajadas (auras, títulos, diárias) de uns
150 pacotes: a fila crescia e a resposta do save e os sinais de vida ficavam presos atrás dela por mais de 7 segundos.

## O conserto

No fim do quadro, `PtPlat_PumpEvents` chama `PtWin_DrainSent( 40 )` (`ptwin_user.cpp`): enquanto uma thread de rede ainda
tem pacote para entregar, o jogo atende no mesmo quadro, **na mesma ordem**, por até 40 ms. O que sobrar fica para o
quadro seguinte; nada é descartado. `s_Senders` conta as threads que acabaram de entregar e ainda não dormiram, para o
quadro não esperar à toa quando não há mais nada.

Só muda o programa do navegador. O server.exe não muda.

## Como medir

`?debugnet` no endereço da página registra cada `recv` com o que sobrou na fila (`left`). Medido no server.exe real, a
5,2 a 6,1 quadros por segundo, depois de `/field 3`:

| Programa | Maior sobra na fila | Vazão depois da rajada |
|---|---|---|
| Antes | 105 KB, e continuava com mais de 70 KB 30 s depois | uns 8 KB a cada 5 s |
| Depois | 29 KB no meio da rajada | rajada de 75 KB lida em menos de 3 s, fila zerada |
