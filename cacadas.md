# Grandes Caçadas

Quatro vezes por dia (12h, 16h, 19h e 22h, Brasília), por 30 minutos, aparece um chefe forte para cada faixa de nível: 10 a 44, 45 a 79, 80 a 139, 140 a 169 e 170 a 200. Todos que ajudarem a derrubar ganham o prêmio, não só quem deu o último golpe. Existe para juntar jogadores no mesmo mapa em qualquer nível.

- **Quem ganha**: quem tirou pelo menos 2% da vida do chefe ou acertou 10 golpes, e quem está no grupo de alguém que tirou (a sacerdotisa que curou), no mesmo mapa e dentro da faixa. Uma vez por caçada e por conta. Quem garantiu a parte e morreu ou caiu da conexão ainda recebe, se voltar em até 3 minutos (`CA_GONE`).
- **Prêmio**: 40 Lembranças e poções da faixa (`lembrancas` e `premio` em `Cacadas.txt`). A primeira caçada do dia da conta dá também EXP e mais Plumas (`Asas_OnHunt`), e o que estiver em `primeira`. O chefe solta equipamentos da faixa como qualquer chefe.
- **Quem chega tarde**: o chefe volta 8 minutos depois de cair (`volta`), se ainda houver 5 minutos de caçada. Quem já ganhou não ganha de novo.
- **Golpes avisados**: os dez chefes têm golpes e fases em `Golpes.txt`, nas linhas `chefe @Nome` (o nome do monstro, porque o mapa muda).
- **A sua parte**: durante a luta a página mostra a vida do chefe, a parte do dano, o lugar e se o prêmio já está garantido. Quando ele cai, os três que mais bateram.
- **Força**: cada caçador depois do primeiro vale mais 60% de vida, e um golpe tira no máximo 1,5% da vida (`Cacadas_Damage`). A vida é um número curto (até 32 mil), por isso o golpe diminui em vez de a vida crescer. Sozinho são pelo menos 67 golpes.
- **Invocações e cristais** valem como golpe do dono (`Cacadas_PetDamage`), também para o nível máximo.
- **Nível alto não atrapalha**: acima do nível máximo da faixa o golpe não fere o chefe (`Cacadas_CanHit`, chamado em `rsKS_CanHit`, `Svr_Damge.cpp`).
- **Onde**: `Cacadas.txt` diz os mapas; em cada horário o servidor escolhe um por faixa, em rodízio. O lugar no mapa é sorteado entre os pontos de nascimento dos monstros. O chefe entra quando o primeiro jogador chega ao mapa e some no fim se ninguém o derrubar.
- **Aviso** no jogo 10 minutos antes, na abertura e na queda do chefe (com o destaque: quem mais feriu).

Arquivos: `[project]/src/SrcServer/Cacadas.cpp` (regras e linhas `#PTDAILY|H|...` para a página), `[project]/dist/server/Cacadas.txt` (horários, prêmios, faixas e mapas; lido de novo a cada 5 minutos, nunca durante uma caçada), `tools/cacadas/chefes.py` (escreve os `HUNT_*.inf`; não refaz os seis primeiros, que têm ajustes feitos à mão). Monstro novo entra também em `MonsterLoad.txt`, e o número de `MonsterLimit.txt` sobe junto. A janela é `cacadas.js`, no site; "Ir até o chefe" usa `PtWeb_GoToPoint` (`AutoHunt.cpp`). A conta guarda a última caçada em `DataServer\Cacadas\<nn>\<conta>.txt`.

Os chefes têm arquivos próprios, com nome fixo, porque na VPS o tradutor de nomes troca o nome dos monstros originais e o servidor procura o chefe pelo nome.

Ensaio, para o GM: `/cacada_ensaio` abre uma caçada agora e `/cacada_parar` fecha. Na VPS: `tools/cacadas/atualizar.sh`.

Mapas com `o_` na frente são do Novo Jogo+: não há caminho a pé, só Teleport Core.

## O Encontro de sábado

Uma vez por semana, sábado às 20h (Brasília), por 30 minutos, um chefe só para todos os níveis juntos: o Devorador de Nomes. É a faixa 6 das mesmas caçadas (`CA_MEET`, `Cacadas.cpp`), então tudo o que está acima vale também, menos isto:

- **Só ele**: nessa hora as outras faixas não abrem, e a faixa 6 não aparece nos outros horários. O mapa troca a cada semana, entre as linhas `cacada 6`.
- **O golpe de todos vale o mesmo**: 0,3% da vida do chefe por golpe (`CA_MEETHIT`), qualquer que seja o nível, dividido conforme o número de caçadores como nas outras. Sozinho são 334 golpes.
- **Os golpes dele pesam igual para todos**: o golpe avisado tira 35% da vida de quem leva (`GP_MEETPART`, `Chefes.cpp`). O golpe comum é fraco, de nível 20.
- **Viagem de graça**: `/encontro_ir` (o botão "Ir ao encontro") leva ao mapa, perto do chefe, de qualquer lugar e nível, só enquanto está aberto. Não sai de castelo, PVP, masmorra nem evento.
- **Prêmio**: 80 Lembranças (`encontro_lembrancas`), poções da faixa de cada um, e a EXP e as Plumas da primeira do dia também pela faixa de cada um.
- **Aviso** para todos 6 horas, 3 horas, 30 e 10 minutos antes. A página recebe a linha `#PTDAILY|H|M|`.
- **Mudar**: `encontro DIA HORA` em `Cacadas.txt` (0 = domingo, 6 = sábado). Sem a linha, não há Encontro.

Cai junto com a Maré e a Hora da EXP das 20h, de propósito: quem vem pelo Encontro já aproveita as duas. No último sábado do mês a final do Torneio é às 21h, depois dele.

Ensaio, para o GM: `/encontro_ensaio` abre agora e `/cacada_parar` fecha.

## Chefes dos mapas no minimapa

Os chefes que nascem nas horas do `.spm` de cada mapa (os dos selos da Jornada) têm lugar e hora anunciados (`[project]/src/SrcServer/Chefes.cpp`):

- **Lugar**: o servidor escolhe antes o próximo ponto de nascimento. Babel, Death Knight, Kelvezu, Mokova e Fury têm lugar fixo.
- **Hora**: todos os chefes vêm no mesmo minuto da hora, sorteado por dia. O minuto de hoje e o de amanhã vão para a página, que mostra o relógio.
- **Espera**: o chefe fica até 60 minutos no mapa mesmo sem ninguém perto. Antes sumia. Enquanto está vivo, não nasce outro igual.
- **Relógio**: a placa em cima do minimapa (no celular, embaixo dos botões do alto) diz quando o chefe caiu, quem mais bateu nele e quando nasce o próximo. O servidor guarda em `DataServer/Chefes.txt` (mapa, chefe, código, hora, nome), então reiniciar não apaga.
- **Posição**: enquanto o chefe anda ou apanha, o servidor manda o lugar dele a cada 2 segundos (`#PTDAILY|H|P|`) e o X acompanha. Longe do alcance do minimapa, no lugar do X aparece uma seta na borda apontando para ele, e a placa diz a distância (`PtWeb_MapMarkDist`).
- **Marca**: X dourado, vai nascer ali; X vermelho, está lá. No minimapa e no mapa grande (`DrawMapMark` em playsub.cpp, `DrawFullZoomMapMarks` em FullZoomMap.cpp). A página põe as marcas com `PtWeb_MapMark`. As Grandes Caçadas usam as mesmas.

## O jeito de lutar dos chefes

Os chefes dos 12 capítulos avisam o golpe no chão antes de bater, e quem sai a tempo não leva nada. A lista está em `Golpes.txt` e a regra em `Chefes.cpp`.

- **Aviso**: um anel no chão (`PtWeb_BlowDraw`, `AutoHunt.cpp`) e uma faixa na página com o tempo que falta (`cacadas.js`; no celular, também vibra). Vermelho: saia de dentro. Verde: corra para dentro.
- **Golpes**: `A` cai embaixo de um jogador, `B` embaixo de até quatro, `C` em volta do chefe e `L` no mapa em volta, menos ao lado do chefe.
- **Fases**: aos 66% e aos 33% da vida o chefe fala, chama ajudantes e passa para a lista de golpes seguinte.
- **Força**: duas vezes o golpe mais forte do chefe, até 60% da vida de quem leva. Um erro só nunca mata quem estava com a vida cheia. O golpe acerta de qualquer distância (`rsBLOW_NOW`, `smPacket.h`).
- **Números**: a linha `ajuste` diz a força, o tempo de aviso, o intervalo entre golpes de cada fase e o tamanho dos círculos. O alto do arquivo explica cada campo.
- **Página**: `#PTDAILY|H|G|tipo;ms;raio;x;z...` é o aviso e `#PTDAILY|H|F|fase;fala` é a mudança de fase.

Ensaio, para o GM: `/chefe_gm` traz o chefe do mapa em que ele está.

## Tamanho e presença dos chefes

Só o visual muda: vida, dano e prêmio continuam os mesmos.

- **Tamanho**: ao nascer, todo World Boss (mapas, Grandes Caçadas, Zona de Guerra) cresce conforme o nível (`Chefes_Grand`, `Chefes.cpp`): altura vista de 105 + 0,8 por nível, sendo 60 a de um jogador. Nunca encolhe e a largura tem teto. O alcance do golpe acompanha o corpo. Não mexa no `*모델크기` dos `.inf` para isso. A Torre e as masmorras não passam por aqui.
- **Tabela** `ChefesTamanho.h`: altura e meia largura de cada modelo, medidas dentro do jogo com o corpo em pose, e a cor da aura (0 brasa, 1 gelo, 2 veneno, 3 sombra, 4 ouro). A altura escrita no modelo não serve: não conta asas nem pose. Chefe novo sem linha na tabela cresce 1,35 vez.
- **Ajuste**: `tamanho` em `[project]/dist/server/Golpes.txt` (100 = normal, 0 = tamanho antigo, até 200). Vale para os próximos a nascer.
- **No cliente** (`rsIS_WORLD_BOSS`, `smPacket.h`; o servidor marca em `dwTemp[9]`): chão queimado e brasas (`PTAURA_BOSS`, segue a opção de auras), sombra maior, voz mais grave, tremor leve da câmera nos golpes e na queda (`PtBoss_Quake`). Quando o chefe tampa o personagem, ele fica transparente (`PtBoss_Glass`, `auravisual.cpp`).
