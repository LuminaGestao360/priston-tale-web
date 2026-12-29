# Animais perdidos (captura de pets)

Segundo caminho para o mesmo pet. O filhote continua caindo dos monstros como antes (`pets.md`).

## Regras

- A cada 30 minutos aparecem três animais, um por faixa do mundo: um raro dos mapas 8 a 30, um raro dos mapas 36 a 76 e um Prime dos mapas 95 a 140. Ficam 12 minutos, com aviso 10 minutos antes.
- Comum só cai de monstro. Pet de chefe só vem do chefe. O dragão não muda.
- O animal não é monstro: ninguém bate nele, e cada jogador tem a sua própria chance.
- Cada tentativa gasta um Guizo. O Guizo não é item da bolsa e **nunca é vendido**: começa com 3, guarda até 5, ganha 1 a cada 250 monstros do seu nível e 1 por dia com Lyra ou Theo no Refúgio.
- Raro pede 5 acertos e Prime 7. No terceiro erro o animal foge; a tentativa seguinte começa com metade da confiança. São 3 tentativas por animal.
- Até 2 animais ganhos por dia, sendo no máximo 1 Prime.
- Pet repetido vira estrela.

## Onde está

- `SrcServer/Captura.cpp`: o servidor inteiro; o cabeçalho lista os comandos e as linhas `#PTDAILY|CAP|`. Grava em `DataServer\Captura\`.
- `Pet.cpp`, trecho "the lost ones": desenha o animal na tela de quem joga (`PtWeb_Wild`). Durante a tentativa o personagem não perde vida, os monstros não são desenhados e a câmera vira para o animal.
- Site: `captura.js` (janela, convite, aro) e `captura-artes.js` (Guizo, aro e ponteiro). As cruzes no mapa são as posições 29 a 31 de `_PtWeb_MapMark`.

## Ajustar sem compilar

Arquivo `Captura.txt` na pasta do servidor (não é obrigatório, relido a cada 5 minutos), uma chave e um número por linha:

`ligado` `fica` `aviso` `por_dia` `prime_por_dia` `tentativas` `guizo_monstros` `guizo_maximo` `guizo_inicio` `guizo_refugio`

`ligado 0` desliga tudo: a entrada some do Menu.

## Testar

Conta de GM: `/captura_gm ja` traz três animais na hora e `/captura_gm guizos` enche os Guizos e zera o limite do dia.

## Publicar

O servidor entra com `tools/captura/atualizar.sh`, colado na VPS. O jogo e o site entram pelos PRs de sempre.
