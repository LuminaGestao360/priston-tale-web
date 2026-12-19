# Sair e trocar de personagem (navegador)

No navegador o programa do jogo não pode terminar: antes, ao clicar em **Quit** o jogo salvava,
saía do laço principal e a página ficava parada para sempre em "Saindo do Jogo". Agora, depois
que o servidor confirma o salvamento, o jogo fecha a conexão e recomeça a página sozinho:

- **Sair do jogo**: volta à tela de login.
- **Trocar de personagem**: entra de novo sozinho com o mesmo ID e senha, escolhe o mesmo
  servidor e abre a seleção de personagem (sem o filme de abertura).

Só o cliente muda (`game.wasm`); o `server.exe` não precisa ser atualizado.

## Como funciona

- O botão Quit da barra do jogo (`sinbaram/sinInterFace.cpp`) pergunta primeiro à página
  (`Module.ptQuitMenu`, janela "Sair" do site em `ptui.js` do eternalpriston). Sem a janela, sai
  como antes (agora para a tela de login, sem travar). Shift+Esc continua saindo direto.
- A janela chama `Module._PtWeb_Quit(1)` (trocar de personagem) ou `_PtWeb_Quit(0)` (sair).
  Ela responde 0 quando o jogo recusa sair: em luta (10 s sem lutar) ou com baú, troca ou forja
  aberta; o jogo mostra o aviso de sempre.
- `PtWeb_AfterQuit` (`Winmain.cpp`), logo depois do laço principal: fecha as conexões
  (`DisconnectServerFull`), e para "trocar de personagem" guarda no `sessionStorage` da aba
  (`pt-relogin`) o ID, a senha (em hex) e o servidor escolhido, e recarrega a página. Se a página
  tiver `Module.ptGameExited(modo)` e ela devolver verdadeiro, quem recarrega é a página.
- `HoOpening::Init` (`HoBaram/HoOpening.cpp`) lê `pt-relogin` uma vez e apaga na hora; vale por
  2 minutos. Com ele, liga o login automático antigo (`HoCommandLineFlag`, o mesmo da HanGame) e,
  na lista de servidores, entra sozinho no mesmo servidor e desliga o login automático. Se o
  login falhar, aparece a tela de login normal.

## Testar

1. Entre no jogo, clique em **Quit** e escolha **Trocar de personagem**: depois de "Saindo do
   Jogo", a página recarrega e para na seleção de personagem.
2. **Sair do jogo**: a página recarrega na tela de login.
3. Durante uma luta: a janela avisa que agora não dá.
