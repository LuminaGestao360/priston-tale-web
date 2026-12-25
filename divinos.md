# Set Divino (`DA317` armadura, `DA417` roupão)

O topo dos itens, com o tema de quatro deuses. Cada classe veste a cor do deus que a protege, sobre o mesmo ouro:

| Deus | Cor | Classes |
| --- | --- | --- |
| Migal | vermelho | Lutador, Atalanta, Assassina |
| Midranda | azul da noite | Mecânico, Cavaleiro, Xamã |
| Muspell | azul de gelo | Arqueira, Mago, Artista Marcial |
| Ramiel | verde | Pikeman, Sacerdotisa |

**Hoje é só para ver no jogo.** Não cai de monstro, não está em loja nenhuma e não se compra. Um GM cria com
`/@get DA317` (armadura) ou `/@get DA417` (roupão: Mago, Sacerdotisa e Xamã). Os números são cópia do set Eterno
(`DA316`, `DA416`), porque a força e o caminho para ganhar ainda não foram decididos.
O `/DeckMeOut!` e o `/MakeMeTester` de GM no nível 200 também já escolhem o set divino, por ser o item de número mais alto.

## De onde vem
- O corpo `045` das 11 classes é o `025` (Armadura Mágica, `DA126`), que já estava nos arquivos, com as texturas repintadas.
- Tudo é refeito por `python3 -I tools/divinos/gerar.py ../eternalpriston`: corpos, texturas, item no chão, ícone, fichas,
  `tools/divinos/arquivos.txt` (somas para a VPS) e `src/lib/divinos-manifest.ts` do site. A paleta de cada deus está no
  começo do arquivo. Não edite os arquivos gerados à mão.
- As texturas `dv...` têm nome do mesmo tamanho do original, porque o `.inx` e o `.smd` guardam o nome em campo fixo.

## No código
- `playmodel.h`: a linha `X045.ini` em cada tabela de corpos (as normais e as do modo cômico); `ARMOR_FILE_MAX` é 75.
- `playsub.cpp`, `NewArmorModel`: o número 17 (`0x5000`) veste o corpo 045.
- `playsub.cpp`, `ArmorIndexOfCode`: a conta antiga de número para corpo vai só até a entrada 53. Antes, os trajes de praia
  femininos (`DA155`, `DA255`) passavam disso e apareciam como a Armadura Mágica.
- `sinbaram/sinItem_Divino.h`: os dois itens. Cliente e servidor precisam da mesma lista.

## Publicar
1. Jogo e site como sempre (`site-build` pelo CI, `game-source.ts`, Publicar no Lovable).
2. Na VPS, depois de o CI montar o `server.exe` novo: `tools/divinos/atualizar.sh`.
