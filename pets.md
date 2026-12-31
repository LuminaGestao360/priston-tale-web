# Pets (companheiros)

56 criaturas do próprio jogo, em tamanho reduzido, que andam com o personagem, crescem, evoluem e dão bônus. Nenhum bônus vale contra jogadores nem no Torneio dos Campeões (campo 83).

| Classe | Quantos | Como vem | Chance (`Pets.txt`) | Garantia |
|---|---|---|---|---|
| Comum | 8 | da própria espécie, nos mapas do começo | 1 em 600 | 1.500 monstros |
| Raro | 19 | da própria espécie; os 4 dragões (Terry, Nepsys, Io, Mute) se escolhem ou se compram | 1 em 2000 | 5.000 |
| Prime | 14 | da própria espécie, mapas de nível 100 ou mais | 1 em 5000 | 12.000 |
| Boss | 6 | Fada: chefes de mapa. Lobo Ancestral: chefes de masmorra. Lord Hopy: Grandes Caçadas. Dama das Chamas, Fúria, Najan: delas mesmas | 1 em 100 a 150 | o dobro: 200 a 300 chefes |
| Ultimate | 9 | Babel, Kelvezu, Midranda, Aragonian, Samsara, Eragon, Deius, Draxos, Yagditha: do próprio chefe | 1 em 60 | 120 chefes |

Boss e Ultimate só contam do chefe de verdade (o que o horário do mapa, a masmorra ou a caçada trouxe) e de nível 100 ou mais.

## Regras

- **Garantia contra azar**: o servidor conta, por espécie, quantos monstros caíram sem o filhote vir (`C especie numero` no arquivo do personagem). Na conta da garantia ele vem com certeza. Vale também para cada estrela. Sem limite de tempo; a conta volta a zero quando ele vem.
- **O dragão, companheiro principal**: um dos quatro anda com o personagem desde o nível 1, de graça. É o mesmo do guia de iniciantes, que continua ensinando, mas sem corpo próprio. Até o nível 10 ele nunca cai em batalha.
  - No **nível 10** o jogador confirma o dragão ou troca por outro dos quatro, uma vez, em qualquer lugar. O nível, o nome e o resto vão junto.
  - Quem já passou do 10 e não tem dragão recebe a cena "eu demorei, mas voltei" e escolhe um.
  - Os outros três: 1900 gemas ou 6000 Lembranças.
  - A última forma (Desperto) de um dragão espera o nível 163 do personagem (`despertar`, capítulo 11 da história). Quem já despertou continua.
- **Buscar do chão** (só fora das cidades; vale para qualquer pet). Todo pet pega tudo o que o jogador marcar, desde filhote; cada fase busca mais longe, e o desperto, com o dobro do alcance. O jogador marca por tipo na janela "Meu pet" (ouro, poções, sheltoms, armas, defesa, joias, outros) e pode pedir só o que é bom para o seu nível. Antes o filhote só carregava ouro, e "só raros" não trazia nada: parecia defeito.
  - Os tipos são os `LOOT_` de `sinPetBonus.h`, um número só: `/pet_pega N`, guardado na linha `G N` do personagem. Um servidor antigo não conhece o comando: aí a página guarda no navegador e entrega ao jogo com `_PtWeb_PetLoot(N)`. `/pet_buscar` continua para uma página antiga.
  - A cidade é lida de `StageField[OnStageField]->State` (`InTown`). `OnStageFieldState` fica com o valor do mapa anterior depois de um teleporte, e o pet passava a caçada sem pegar nada.
  - É o mesmo pedido do clique do jogador, com as mesmas regras de grupo, ouro e mochila. O que não cabe na mochila fica no chão por 15 segundos antes de outra tentativa, e o resto ele continua pegando; ele avisa quando falta espaço.
  - Não traz de volta o que o próprio dono jogou fora, e espera 8 segundos pelo que caiu perto de outro jogador.
  - A auto-caça deixa para ele o que ele vai buscar, e o personagem não para de lutar.
- **Fala** (um balão por vez, só na tela do dono): ao entrar, ao sair, em certos níveis, quando cai algo raro, com a mochila cheia e perto de um segredo ainda não achado (para e olha para o lado; não diz mais nada). Só os dragões falam; os outros se fazem entender.
- **Papel**: Ataque (mais dano na Força do Mundo), Cura (% da vida a cada 10 s), Defesa (defesa, absorção e mais vida na Força do Mundo), Buff (vida, mana, precisão), Sorte (% de ouro). Todos dão EXP, e dano e vida na Força do Mundo (`forca.md`).
- **Crescer**: 1 ponto por monstro, 25 por chefe (até 30 níveis abaixo do dono). Nível 1 a 30. Cada nível pede 3 x nível² até o 9, 12 x nível² do 10 ao 19 e 30 x nível² daí em diante: quem anda com ele desde o começo tem um jovem perto do nível 50 e um adulto perto do 100. Quem já tinha pet não perdeu nada; o que sobrava virou nível.
- **Petisco**: mata a fome (+40) e faz crescer. Pago em **Lembranças** dá 3% do nível, só os 5 primeiros do dia; pago em **gemas** dá 10%, sem limite por dia, e a janela tem o botão que dá de uma vez os que faltam para o próximo nível (`/pet_petisco_gemas N`). Assim se chega à última forma caçando ou com gemas. Os números são as linhas `petisco` e `petisco_cresce` do `Pets.txt`. Parado no nível 10 ou 20 com a barra cheia, ele espera evoluir e não cresce com petisco nenhum.
- **Evoluir** nos níveis 10, 20 e 30 (filhote, jovem, adulto, desperto). Sem evoluir ele não passa do nível.
- **Fortalecer**: 5 estrelas, nunca falha. Achar outro igual dá uma estrela grátis.
- **Afinidade**: corações com 1, 5, 20, 50 e 100 horas de batalha juntos, +1% de EXP cada. Minuto sem matar não conta.
- **Cuidar**: a fome cai 1 a cada 12 monstros (abaixo de 25, metade do bônus); a vida cai 1 a cada 25 (o dobro com fome 0), 4 por chefe e 25 quando o dono morre. Com vida 0 ele cai, mas nunca se perde: reanimar, ou esperar 2 horas.
- Tudo que se paga em gemas também se paga em Lembranças. Pagar só economiza tempo.
- **Desenho**: 8 pets por tela na cidade, 12 fora, e só o próprio quando há muita gente. No celular, 4. O tamanho sai de `Body`.

Os quatro mascotes de aluguel da Loja (BI152 a BI172) saíram da venda. Quem alugou usa até o fim.

## O movimento

Tudo em `Pet.cpp`, só na tela: nada disto vai ao servidor.

- **Tamanho** (`Body`; uma pessoa tem 60): filhote 26 a 32 (cabe no colo), jovem 36 a 45 (cintura), adulto 54 a 62 (passa do ombro), desperto 76 (maior que o dono). Cresce um pouco a cada nível. A largura também tem teto por fase. Na cidade para em 46; em multidão ou na cidade pelo celular, em 34; no celular fora dela, em 58.
- **Ultimate** (os 9 chefes): filhote 84 a 90, jovem 96 a 106, adulto 114 a 124, desperto 140. Na cidade para em 96; no celular fora dela, também em 96; em multidão ou na cidade pelo celular, em 66. O tamanho vem do corpo como ele é visto (`SizeSeen`), não do que está escrito no arquivo do modelo: o Kelvezu adulto aparecia com 33 de altura, menor que um Hopy, porque o arquivo dele conta a cauda como largura. O rastro de luz vem desde filhote. Ele anda do lado do dono que fica longe da câmera, para não tapar o personagem.
- **Andar**: cada pet tem velocidade própria, que cresce e morre aos poucos, e vira antes de andar. Perto anda, longe corre (`CLIP_RUN`). O passo do modelo é medido no próprio arquivo (`Measure`), para o pé não escorregar. Os que voam inclinam nas curvas. De uma animação para outra a pose passa em 0,24 s.
- **Parado**: depois de 3,5 s com o dono parado, ele passeia em volta.
- **Atacar**: quando o dono luta, o pet corre até o monstro, bate e volta. É só o desenho: o dano dele continua sendo a % que o golpe do dono já leva (`forca.md`), calculada no servidor. O pet é um complemento, não um segundo atacante.
- **Trocar de pet**: o modelo é lido aos pedaços, um por quadro (`modelload.h`), com o pet antigo na tela até o novo ficar pronto. Lido de uma vez, o jogo parava e o som, que sai da mesma linha de trabalho, falhava.

## Refúgio dos Companheiros

A Maré do Esquecimento fez os donos esquecerem os seus animais, mas os animais não esqueceram os donos. **Lyra**, em Ricarten, e **Theo**, em Pillai, cuidam deles até alguém voltar a chamá-los por um nome. Em volta de cada um ficam um Hopy, um Kakoa e um Lobo Dourado. Clicar em qualquer um abre a janela Pets, que ali também leva às Montarias.

- **Só no Refúgio** (até 500 passos do tratador, por 30 minutos depois da conversa): comprar, evoluir, fortalecer e reanimar.
- **Em qualquer lugar**: escolher o primeiro dragão, confirmar no nível 10, chamar, dar petisco, curativo e nome. Longe do Refúgio, a janela tem o botão que leva o personagem até lá.
- `refugio 0` no `Pets.txt` libera tudo em qualquer lugar.
- NPCs: `GameServer/NPC/refugio-*.npc` com `*텔레포트 11` (`Svr_Damge.cpp` chama `Pets_OnRefuge`). `tools/pets/npc_pets.py` põe nos mapas das cidades; o `tools/noite/atualizar.sh` já faz isso. Os `.spc` do repositório continuam sem eles.

## Onde está

- Animais perdidos: raros e Prime também podem ser ganhos nos mapas (`captura.md`, `SrcServer/Captura.cpp`).
- `SrcServer/Pets.cpp`: servidor inteiro; o cabeçalho lista os comandos e as linhas `#PTDAILY|PET|`. Grava em `DataServer\Pets\NN\<personagem>.txt`.
- `dist/server/Pets.txt`: chances e preços, relido sem reiniciar.
- `sinbaram/sinPetBonus.h`: classe, papel e fórmulas, usados pelo servidor e pelo jogo.
- `Pet.cpp`: desenho, andar, tamanho, buscar do chão, fala, cura e nomes.
- `Segredos_Near` (Segredos.cpp): diz ao servidor de pets o lado de um segredo perto. O lugar e a palavra não saem dali.
- A cena do encontro é contada pelo site (`encontro.js`) com a câmera do modo foto; o dragão obedece daqui (`Pet.cpp`), só na tela de quem joga, sem nada ir ao servidor:
  - `_PtWeb_PetScene(passo)`: 1 escondido, 2 espiando, 3 perto, 4 ao lado, 5 festa (duas voltas), 6 um passo atrás, 0 acaba. O primeiro passo escolhe o lado com mais espaço e boa vista e responde com ele, em graus; -1 quando ainda não há dragão na tela. No fim, o personagem olha para um lado livre e a câmera do jogo começa atrás dele, sem nada na frente.
  - `_PtWeb_PetSceneView(giro, inclinação, distância, altura, mira)`: quanto do caminho da câmera até os dois está livre (0 a 1), pelas paredes e árvores desenhadas no mapa.
  - `_PtWeb_PetHop(vezes)`: pulinhos no lugar. `_PtWeb_PhotoAim(parte)` (`PhotoMode.h`): a câmera olha o personagem (0), o dragão (1) ou entre os dois.
- `_PtWeb_PetSay(ms)`: o dragão diz `Module.ptPetSays` (até 90 letras) no balão, no mundo; 0 se ele não está ali. O site usa nos primeiros passos, na primeira visita a cada mapa e no primeiro Selo (`dragao-historia.js`).
- Site: `pets.js` (janelas "Meu pet" e "Coleção de pets"), `coleta.js` (os tipos), `encontro.js` (o encontro), `dragao.js` (a volta, a escolha do nível 10 e as lembranças), `dragao-historia.js` (o que ele diz), `pets-historia.js` (nomes, como conseguir, histórias e as mesmas fórmulas), `pets-artes.js` (retratos).
- `tools/pets/arquivos.txt`: modelos que a VPS precisa ter em `data/`.

**Pet novo**: uma linha no fim de cada tabela, na mesma ordem: `sinPetBonus`, `Kind` (Pets.cpp), `PetInfo` (Pet.cpp), `PETS` (pets-historia.js) e o retrato. O número é gravado no personagem: nunca mudar a ordem nem tirar um.

## Testar

Todo personagem de uma conta de GM (`*GM_ACCOUNT`) tem os 56 pets (os que faltam entram no nível 1) e gemas que não acabam. Comandos: `/pet_dar N`, `/pet_usar N`, `/pet_nivel N`, `/pet_testar vida fome minutos`.

`tools/pets/teste.cpp` confere as contas de crescer: `g++ -I"[project]/src/sinbaram" tools/pets/teste.cpp -o /tmp/pets && /tmp/pets`.
