# Chama do Clã e Livro do Clã

## A Chama
Toda semana (de segunda, meia-noite de Brasília, a domingo) o clã tem cinco metas. Com **três cumpridas e pelo menos três pessoas ajudando**, a Chama acende.

| Meta | A parte de cada um | Conta |
|---|---|---|
| Selos | 2 | Selo novo na Jornada |
| Elos | 10 | Elo feito em um chefe, `elos.md` |
| Masmorras juntos | 2 | desafio vencido em grupo |
| Chefes | 10 | chefe até 40 níveis abaixo do seu |
| Ajuda aos novatos | 3 | chefe ou masmorra ao lado de alguém 10 níveis abaixo |

- A meta do clã é a parte vezes os membros que jogaram desde a semana passada, no mínimo 3 e no máximo 30. Clã pequeno e grande têm a mesma dificuldade.
- Uma pessoa conta no máximo três partes em cada meta: ninguém carrega o clã sozinho.
- **A semana é da pessoa:** fica com quem fez a sua parte em alguma meta, e também dá 30 Lembranças (uma vez por conta em cada semana). Quem ajuda depois de acesa ainda ganha.
- **Força do clã** (`forca.md`): 2 semanas suas dão 1% de dano e vida, 6 dão 2%, 12 dão 3% e 24 dão 4%. Vale enquanto você está em um clã, qualquer um. Trocar de clã não apaga semanas, e semana perdida não tira nada.

## O Livro
O servidor escreve sozinho o que o clã viveu: a fundação, níveis, a primeira vitória em cada chefe, membro em nível redondo, casamento, Chama acesa e Elo inédito no mundo. Líder e vice escolhem um feito para o destaque. O livro não se apaga pela janela.

## Onde está
- `SrcServer/Chama.cpp` (as linhas para a página estão no começo), `ChamaConta.h` (contas), `dist/server/Chama.txt` (números, relidos a cada 5 minutos; `ligada 0` desliga) e a linha `cla` do `Forca.txt`.
- Quem avisa: `Jornada.cpp` (Selos), `Elos.cpp`, `Masmorras.cpp`, `OnSever.cpp` (chefes), `Casamento.cpp`, `ClanInGame.cpp` (nível do clã).
- Arquivos: `DataServer\Chama\cla-<n>.txt`, `livro-<n>.txt` e `<nn>\<personagem>.txt`.
- Página: `chama.js`, nas abas Chama e Livro de `cla.js`.
- Teste das contas: `g++ -D__int64="long long" -I"[project]/src/SrcServer" tools/chama/teste.cpp`. Marca no `server.exe`: `CHAMA-1`.
