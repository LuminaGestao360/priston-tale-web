# Força do Mundo

O percentual de dano e de vida que o personagem ganha por tudo o que conquistou no mundo, em **uma soma só**, por cima do set e do aging. Parte 5 da Bíblia do jogo.

| Fonte | Máximo | Como sobe | Hoje |
|---|---|---|---|
| Asa | 17% | a forma da asa que evolui, `asas.md` (Folha 2, Fada 3, Andorinha 4, Corvo 5, Cristal 6, Maré 8, Fênix 10, Dragão 12) +1 por nível de brilho | ligada |
| Selos | 12% | +0,5 por capítulo com Prata em todos os mapas, +0,5 com Ouro | ligada |
| Pet ao lado | 10% | poder dele (1 a 11). Ataque: até 15 de dano e 5 de vida. Defesa: o contrário | ligada |
| Ordem | 10% | 1 por posto, dos dez postos da Ordem | ligada |
| Casamento | 10% | Bodas 2, 2, 4, 8, 10, com o par no mesmo mapa | ligada |
| Álbum de pets | 8% | +1 a cada 7 espécies | ligada |
| Marcos do Mundo | 4% | +0,5 a cada 8 achados, `contratos.md` | ligada |
| Clã | 4% | semanas da Chama do Clã: 2, 6, 12 e 24 dão 1 cada, `chama.md` | ligada |
| Ofício | 5% | | espera a obra dele |

- **Onde vale:** inteira contra monstros. Metade entre jogadores (Zona de Guerra, castelo, duelo). Nada na Arena e no Torneio, nem dano nem vida. O dano não entra no castelo nem no SOD contra monstros, porque lá os pontos vêm do dano.
- A aparência é livre: a Força usa a forma que a asa dele alcançou, não a que está vestida. As asas de conquista (Estrela a Glória), e as raras caçadas ou compradas depois que a asa passou a evoluir, são só aparência.
- O bônus de dano do pet de Ataque, que era separado, agora é a parte do pet nesta soma. O que asa, pet e Selos já davam em pontos continua.
- O casal longe um do outro ainda não soma: a metade depende do Voto da semana (obra 7).

## Onde está
- `SrcServer/Forca.cpp` (servidor), `ForcaConta.h` (as contas, sem nada do servidor), `dist/server/Forca.txt` (números, relidos a cada 5 minutos; `ligada 0` desliga tudo).
- Dano: `Forca_Damage` dentro de `Aura_Damage` (monstros) e `Forca_Power` em `rsSendAttackUser` (jogadores).
- Vida: quem calcula é o jogo (`SetItemToChar`, `sinInvenTory.cpp`), com o número que o servidor manda em `#PTFORCA|` (o jogo pede com `/forca_vida`; quem está com o jogo antigo não recebe a linha, que apareceria no chat), já com o desconto do mapa.
- Uma fonte nova: um `FM_` em `ForcaConta.h`, uma linha em `Work()` e o nome em `forca.js`.
- Janela: `forca.js` no site, linha `#PTDAILY|FOR|`.
- Teste das contas: `tools/forca/teste.cpp`.
- Marca no `server.exe`: `#PTDAILY|FOR|`.
