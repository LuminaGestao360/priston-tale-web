# Conta nova só pelo site

A tela de entrada do jogo não tem lista de contas: a primeira senha digitada para um ID virava a senha dele. Um erro de digitação criava uma conta vazia ("perdi meu personagem"), e qualquer um podia criar IDs ou tomar o de quem estava sem senha gravada.

Agora, quando chega um ID sem senha gravada (`DataServer\password\<id>.pw`), o servidor pergunta ao site (`SrcServer/Contas.cpp`):

| Resposta do site | O que acontece |
|---|---|
| `site`: o ID é de uma conta e a senha é a dela | entra, e a senha fica gravada como sempre |
| `senha`: o ID é de uma conta, com outra senha | "senha incorreta" |
| `livre`: ninguém tem o ID | "este ID não existe", a não ser que ele já tenha jogado aqui (`userinfo`): esse entra como antes |
| não respondeu em 6 segundos | "tente de novo daqui a pouco" |

**Quem já tem senha gravada nunca passa por aqui.** Entra igual, com o site no ar ou não.

## Quem fala com o site

O `server.exe` não acessa a internet. `tools/contas/contas.py` roda na VPS e os dois trocam arquivos em `DataServer/contas/` (`pede`, `diz`). Vai só um resumo SHA-256 de `id:senha`. O site confere em `/api/public/conta-conferir`, e só responde a quem tem a chave do painel (`painel/chave`).

A cada minuto o programa pergunta se o site está no ar e grava a hora em `contas/vivo`. Com essa hora velha (3 minutos) ou sem o arquivo, o servidor **aceita como antes**. Por isso a ordem não importa: antes de publicar o site, sem o programa instalado, no jogo solo ou com o site fora do ar, nada muda e ninguém fica de fora.

## Ligar e desligar

`tools/contas/instalar.sh` na VPS, depois do `server.exe` novo (marca `CONTAS-1`). Não reinicia o jogo. `bash /root/contas.sh desligar` volta ao que era.
