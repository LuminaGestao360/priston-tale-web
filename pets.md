# Pets (companheiros)

56 criaturas do próprio jogo, em tamanho reduzido, que andam com o personagem, crescem, evoluem e dão bônus. Nenhum bônus vale contra jogadores nem no Torneio dos Campeões (campo 83).

| Classe | Quantos | Como vem | Chance (`Pets.txt`) |
|---|---|---|---|
| Comum | 8 | da própria espécie, nos mapas do começo | 1 em 600 |
| Raro | 19 | da própria espécie; os 4 dragões (Terry, Nepsys, Io, Mute) se escolhem ou se compram | 1 em 2000 |
| Prime | 14 | da própria espécie, mapas de nível 100 ou mais | 1 em 5000 |
| Boss | 6 | Fada: chefes de mapa. Lobo Ancestral: chefes de masmorra. Lord Hopy: Grandes Caçadas. Dama das Chamas, Fúria, Najan: delas mesmas | 1 em 100 a 150 |
| Ultimate | 9 | Babel, Kelvezu, Midranda, Aragonian, Samsara, Eragon, Deius, Draxos, Yagditha: do próprio chefe | 1 em 60 |

Boss e Ultimate só contam do chefe de verdade (o que o horário do mapa, a masmorra ou a caçada trouxe) e de nível 100 ou mais.

## Regras

- **Primeiro dragão**: grátis no nível 10. Os outros três: 1900 gemas ou 6000 Lembranças.
- **Papel**: Ataque (mais dano na Força do Mundo), Cura (% da vida a cada 10 s), Defesa (defesa, absorção e mais vida na Força do Mundo), Buff (vida, mana, precisão), Sorte (% de ouro). Todos dão EXP, e dano e vida na Força do Mundo (`forca.md`).
- **Crescer**: 1 ponto por monstro, 25 por chefe (até 30 níveis abaixo do dono). Nível 1 a 30, cada nível pede 30 x nível².
- **Evoluir** nos níveis 10, 20 e 30 (filhote, jovem, adulto, desperto). Sem evoluir ele não passa do nível.
- **Fortalecer**: 5 estrelas, nunca falha. Achar outro igual dá uma estrela grátis.
- **Afinidade**: corações com 1, 5, 20, 50 e 100 horas de batalha juntos, +1% de EXP cada. Minuto sem matar não conta.
- **Cuidar**: a fome cai 1 a cada 12 monstros (abaixo de 25, metade do bônus); a vida cai 1 a cada 25 (o dobro com fome 0), 4 por chefe e 25 quando o dono morre. Com vida 0 ele cai, mas nunca se perde: reanimar, ou esperar 2 horas.
- Tudo que se paga em gemas também se paga em Lembranças. Pagar só economiza tempo.
- **Desenho**: 8 pets por tela na cidade, 12 fora, e só o próprio quando há muita gente. A altura e a largura têm teto (`PET_WIDE`).

Os quatro mascotes de aluguel da Loja (BI152 a BI172) saíram da venda. Quem alugou usa até o fim.

## O movimento

Tudo em `Pet.cpp`, só na tela: nada disto vai ao servidor.

- **Tamanho**: 1,05 / 1,25 / 1,45 / 1,65 da altura da tabela (filhote, jovem, adulto, desperto), com teto por fase. O dono pediu maior: os números antigos (0,68 a 1,12) deixavam o pet do tamanho do pé.
- **Andar**: cada pet tem velocidade própria, que cresce e morre aos poucos, e vira antes de andar. Perto anda, longe corre (`CLIP_RUN`). O passo do modelo é medido no próprio arquivo (`Measure`), para o pé não escorregar. Os que voam inclinam nas curvas. De uma animação para outra a pose passa em 0,24 s.
- **Parado**: depois de 3,5 s com o dono parado, ele passeia em volta.
- **Atacar**: quando o dono luta, o pet corre até o monstro, bate e volta. É só o desenho: o dano dele continua sendo a % que o golpe do dono já leva (`forca.md`), calculada no servidor. O pet é um complemento, não um segundo atacante.
- **Trocar de pet**: o modelo é lido aos pedaços, um por quadro (`modelload.h`), com o pet antigo na tela até o novo ficar pronto. Lido de uma vez, o jogo parava e o som, que sai da mesma linha de trabalho, falhava.

## Refúgio dos Companheiros

A Maré do Esquecimento fez os donos esquecerem os seus animais, mas os animais não esqueceram os donos. **Lyra**, em Ricarten, e **Theo**, em Pillai, cuidam deles até alguém voltar a chamá-los por um nome. Em volta de cada um ficam um Hopy, um Kakoa e um Lobo Dourado. Clicar em qualquer um abre a janela Pets, que ali também leva às Montarias.

- **Só no Refúgio** (até 500 passos do tratador, por 30 minutos depois da conversa): escolher, comprar, evoluir, fortalecer e reanimar.
- **Em qualquer lugar**: chamar, dar petisco, curativo e nome. Longe do Refúgio, a janela tem o botão que leva o personagem até lá.
- `refugio 0` no `Pets.txt` libera tudo em qualquer lugar.
- NPCs: `GameServer/NPC/refugio-*.npc` com `*텔레포트 11` (`Svr_Damge.cpp` chama `Pets_OnRefuge`). `tools/pets/npc_pets.py` põe nos mapas das cidades; o `tools/noite/atualizar.sh` já faz isso. Os `.spc` do repositório continuam sem eles.

## Onde está

- `SrcServer/Pets.cpp`: servidor inteiro; o cabeçalho lista os comandos e as linhas `#PTDAILY|PET|`. Grava em `DataServer\Pets\NN\<personagem>.txt`.
- `dist/server/Pets.txt`: chances e preços, relido sem reiniciar.
- `sinbaram/sinPetBonus.h`: classe, papel e fórmulas, usados pelo servidor e pelo jogo.
- `Pet.cpp`: desenho, andar, cura e nomes.
- Site: `pets.js` (janela), `pets-historia.js` (nomes, como conseguir, histórias e as mesmas fórmulas), `pets-artes.js` (retratos).
- `tools/pets/arquivos.txt`: modelos que a VPS precisa ter em `data/`.

**Pet novo**: uma linha no fim de cada tabela, na mesma ordem: `sinPetBonus`, `Kind` (Pets.cpp), `PetInfo` (Pet.cpp), `PETS` (pets-historia.js) e o retrato. O número é gravado no personagem: nunca mudar a ordem nem tirar um.

## Testar

Todo personagem de uma conta de GM (`*GM_ACCOUNT`) tem os 56 pets (os que faltam entram no nível 1) e gemas que não acabam. Comandos: `/pet_dar N`, `/pet_usar N`, `/pet_nivel N`, `/pet_testar vida fome minutos`.
