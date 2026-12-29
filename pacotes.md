# Pacotes: entrar no jogo e trocar de mapa com poucos downloads

O jogo abre os arquivos um por um, e um mapa com monstros e NPCs são milhares deles. Eles viajam em **pacotes
compactados** de arquivos que andam juntos: uma viagem no lugar de dezenas e menos da metade dos bytes.

| | Antes | Agora |
|---|---|---|
| Pacote da entrada (até a tela de personagens) | 114 MB | 24 MB |
| Todos os arquivos do jogo | 6,7 GB em 32 mil arquivos soltos | 2,4 GB em uns 4.700 pacotes |

## Peças

- **`tools/pacotes/pacotes.py`** faz os dois tipos. O formato está no começo do arquivo. Antes do gzip, cada imagem,
  som ou modelo passa por um filtro reversível, como no PNG. O conteúdo que o jogo lê é idêntico, byte por byte.
- **`mapas`** (na VPS): agrupa por mapa (o `.smd` e as figuras escritas nele) e por pasta, em pacotes de até 1,5 MB
  abertos. Grava em `/opt/priston/data/pacotes/` e aponta para eles no `indice.gz`. Rodar de novo só refaz o que mudou.
- **`inicio`** (no site): os arquivos de `inicio.txt`, na ordem em que o jogo os abre, em `public/pacote-inicio/`.
- **`sw.js` do site** (`eternalpriston/src/game-page-site/sw.js`) baixa, abre e guarda. O arquivo de um pacote só vale
  se o hash for o da `data_manifest.txt`. Sem índice, com pacote ruim ou navegador antigo, vem arquivo por arquivo.

O filme antigo de abertura e os sons das habilidades saíram da entrada: quem vem do site com ID e senha
(`pt-relogin`) nunca vê o filme (`HoOpening.cpp`, `PtWeb_Quick`), e cada som é lido quando toca (`effectsnd.cpp`).

## Na VPS

Ligar ou atualizar (não reinicia o jogo, não mexe no Caddy, pede 4,5 GB livres):

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/pacotes/instalar.sh -o /root/pacotes.sh && bash /root/pacotes.sh
```

A cada 10 minutos os arquivos novos ou mudados ganham pacote sozinhos. Com menos de 2 GB livres ele para e o resto
continua vindo solto. Acompanhar: `journalctl -u priston-pacotes -n 5 --no-pager`. Desfazer: `bash /root/pacotes.sh desfazer`.

## Refazer o pacote da entrada

Quando muda um arquivo que ele tem, nada quebra: o hash deixa de bater e o jogo baixa o novo sozinho. Para voltar a
caber no pacote, com os dois repositórios lado a lado:

```
python3 tools/pacotes/pacotes.py inicio data tools/pacotes/inicio.txt ../eternalpriston/public/pacote-inicio ../eternalpriston/src/game-page-site/pacote-inicio.json
```

`inicio.txt` foi gravado jogando: os arquivos pelos quais o jogo espera (`gwait` no canal `pt-downloads`) entre abrir
a página e a tela de personagens, com um pacote vazio.
