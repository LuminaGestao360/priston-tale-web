# Espelho do repositório na VPS

A VPS guarda uma cópia do repositório do jogo e a atualiza a cada minuto (`tools/espelho/`). Com ela, o site e os
comandos da VPS deixam de depender de o repositório ser público.

- **Programa do jogo:** cada commit da `main` vira `/opt/priston/data/programa/<commit>/` (`game.js`, `game.wasm`,
  `sw.js`, `server_worker.js`), que o Caddy já entrega em `https://eternal-priston.duckdns.org/data/programa/`.
  O site lê dali no `GAME_COMMIT`. Versões iguais dividem o mesmo arquivo no disco. Depois de 30 dias a versão é
  apagada, menos a que o site publicado estiver usando.
- **Disco:** com menos de 1,5 GB livres o espelho para sozinho, para o servidor ter onde gravar os personagens.
- **Comandos da VPS:** `/usr/local/bin/curl` atende os endereços `raw.githubusercontent.com/LuminaGestao360/priston-tale-web/...`
  e `releases/download/server64-latest/...` com os arquivos do espelho. Todo o resto vai para o `/usr/bin/curl` sem
  mudança. Assim os comandos já entregues continuam valendo. Quem usa outro programa (`wget`, `urllib`) não passa
  pelo espelho: em script da VPS, baixe com `curl`.
- **server.exe:** o build grava o par `server.exe` + `SDL2.dll` também no ramo `binarios-server64`, sempre com um
  commit só.
- Se o espelho não tem o arquivo, o `curl` avisa na tela e tenta o GitHub direto, o que só funciona com o
  repositório público.

## Na VPS

Instalar ou atualizar (não reinicia o jogo):

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/espelho/instalar.sh -o /root/espelho.sh && bash /root/espelho.sh; hash -r
```

- Situação: `python3 /opt/priston/espelho/espelho.py estado`
- Erros da atualização: `journalctl -u priston-espelho -n 20 --no-pager`
- Desfazer: `bash /root/espelho.sh desfazer`

## Repositório privado

`espelho.py chave` cria na VPS uma chave própria e mostra só a parte pública, que vai em Settings > Deploy keys do
repositório, sem marcar "Allow write access". Depois, `espelho.py origem ssh://git@ssh.github.com:443/DONO/REPO.git`
troca de onde o espelho busca, e só troca se o endereço novo responder. A chave privada nunca sai da VPS.
