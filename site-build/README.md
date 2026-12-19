# Programa do jogo para o site (eternalpriston)

`game.js` e `game.wasm` aqui são o mesmo cliente do navegador de `[project]/src`, compilado com
teto de memória de 2 GB (`-sMAXIMUM_MEMORY=2GB`) em vez dos 4 GB do `game.wasm` da raiz, porque
muitos celulares recusam reservar 4 GB. O site lê estes dois arquivos direto deste repositório,
no commit fixado em `GAME_COMMIT` (`src/lib/game-source.ts` do eternalpriston).

- Compilado no Linux com `scripts/game-client/build.py` do eternalpriston (Emscripten do nixpkgs).
- `version.txt`: os 12 primeiros hex do SHA-256 de `game.wasm`; vai em `GAME_BUILD` no site.
- Depois de mudar o código em `[project]/src`, recompile e troque os três arquivos no mesmo PR.
  Sem isso o site continua com o programa antigo e as janelas novas do site não funcionam.
