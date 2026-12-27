# Masmorras (níveis 20 a 200)

Quatro mapas Laxe Lore que estavam no jogo sem porta e sem monstros. A entrada é a janela "Masmorras" do menu do
site (`masmorras.js` no repositório eternalpriston).

| Nº | Mapa (campo) | Nome | Monstros | Entra com | Chefe | Hora do jogo |
|---|---|---|---|---|---|---|
| 1 | LLCave1 (92) | Ninho dos Lagartos | 145 a 157 | 140 | Najan the Devourer | 2 8 14 20 |
| 2 | LLCave2 (93) | Covil das Feras | 158 a 170 | 153 | Hellbeast | 3 9 15 21 |
| 3 | LLDungeon1 (90) | Salões dos Heróis Esquecidos | 171 a 184 | 166 | Witch of Oblivion | 4 12 20 |
| 4 | LLDungeon2 (91) | Trono de Eragon | 185 a 200 | 180 | Eragon | 0 12 |

Uma hora do jogo dura 48 segundos.

Do nível 20 ao 139 são mapas que já existiam, com um chefe de desafio próprio:

| Nº | Mapa (campo) | Nome | Entra com | Pontua até | Chefe do desafio |
|---|---|---|---|---|---|
| 11 | Dun-3 (15), monstros do Ruin-2 | Catacumbas de Ruinen | 20 | 39 | Grave Keeper 28 |
| 12 | Dun-1 (13) | Prisão Antiga | 40 | 59 | Prison Warden 52 |
| 13 | Dcave (26) | Santuário Sombrio | 60 | 79 | Shade Stalker 74 |
| 14 | Dun-5 (23) | Templo dos Caídos (Cursed Temple 2) | 80 | 99 | Fallen Captain 92 |
| 15 | Dun-4 (22), monstros do ice_2 | Santuário Congelado | 100 | 119 | Frozen Dragon 109 |
| 16 | mine-1 (72) | Mina de Gelo | 120 | 139 | Elder Tulla 126 |

No Templo dos Caídos nascem também oito heróis, um de cada classe (`MS_82` a `MS_89`), com a força, a EXP e os drops dos
vizinhos de mapa. Os modelos são os dos "Cursed" do castelo, que não apareciam em lugar nenhum.

## Faixas

- O Mural tem um ranking para cada faixa de nível: 20 a 59, 60 a 99, 100 a 139 e 140 a 200 (linhas `faixa`). Cada faixa
  tem os seus campeões, com os mesmos prêmios.
- Quem entra acima do nível máximo da masmorra faz o desafio como treino, e o grupo dele também: sem pontos, sem
  recorde, sem Lembranças e sem itens do chefe. Conta o nível na entrada, para ninguém perder o desafio por subir de nível.
- **Onde ficam as salas**: `tools/masmorras/salas.py` acha os lugares. Alguns mapas têm um chão escondido no vazio entre os corredores (`dun-3`, `dun-4`), e uma sala ali deixa o jogador no escuro: use `--skip` e olhe cada sala no jogo.
- **Limite do dia**: 3 vitórias por conta (`limite` no `Masmorras.txt`). As três dão tudo: itens do chefe, baú, Lembranças, pontos e **Plumas** para a asa (linha `pluma`, metade a mais no tempo rápido; `asas.md`). Perder não gasta. Depois delas a porta fica fechada até a meia-noite, menos para entrar na masmorra que o grupo dele já abriu: aí ele só ajuda, sem pontos nem prêmios. Conta GM entra sempre.
- As Lembranças são da conta. Por isso o limite de 3 desafios premiados por dia e o prêmio de campeão também são por conta:
  criar personagens baixos não rende mais.

## Arquivos

- `[project]/dist/server/Masmorras.txt`: nome, nível mínimo, ponto de chegada e texto de cada uma. O servidor relê
  a cada 5 minutos.
- `[project]/src/SrcServer/Masmorras.cpp`: entrada, Desafio, pontos e Mural. O protocolo com a página está no topo do
  arquivo. O servidor confere tudo; a página só mostra.
- `GameServer/Monster/LL_<nível>_<Nome>.inf`, `GameServer/Field/LL*.ase.spm` e `.spp`: gerados por
  `tools/masmorras/gerar.py`. Mude o gerador, não a saída. Exceção: tudo depois da linha `//CONJUNTOS` de um .inf é
  escrito por outros (os conjuntos 150 a 200) e o gerador preserva.
- `tools/masmorras/faixas.py`: escreve os `MS_*.inf` e a lista de monstros do Dun-5. Mude o gerador, não a saída.
- `data/char/monster/` e `[project]/dist/server/char/monster/`: 14 modelos vindos do pacote PKDosCria
  (RaGEZONE). As texturas BMP com cabeçalho "AN" foram convertidas para BMP comum, porque o jogo não lê esse formato.
- `tools/masmorras/atualizar.sh`: põe tudo na VPS, com backup e volta automática. As listas `arquivos-*.txt` ao
  lado dizem o que ele baixa: refaça-as se entrar monstro ou modelo novo.

## Masmorra fechada (salas)

- Entrar na masmorra abre uma sala só do grupo (`SalaDe`, onserver.h): monstros, itens e jogadores de fora não
  aparecem nem são atingidos, e vários grupos podem estar no mesmo mapa. O grupo passa sala por sala (linhas `etapa`:
  ondas, horda, guardião, resistir, contra o tempo), os monstros não renascem, e a última é o chefe. Vidas do grupo e
  tempo total na linha `regra`. 30 segundos depois do chefe (ou ao falhar) a masmorra fecha e todos vão para a cidade.
- `tools/masmorras/salas.py` acha os pontos das salas a partir do chão do mapa (.smd).
- Os baús (linha `bau`) saem junto com o prêmio do chefe, 3 vezes por dia.
- A EXP do prêmio é a dos níveis da masmorra, mesmo para quem está acima. O mesmo vale para as Grandes Caçadas
  (teto da faixa) e as missões do dia (nível médio dos monstros caçados + 10).
- O Teleport "Caçar no mapa" (`/masmorra_caca`, só 1 a 4) continua levando ao mapa aberto.

## Mural

- Solo e equipe têm placares e recordes separados. Em grupo, os outros recebem um convite e podem entrar até cair o
  primeiro monstro.
- Pontos: os da linha `faixa` (sem ela, número da masmorra x 10), e metade a mais abaixo do tempo rápido. O Mural mostra os pontos do dia, quem venceu
  mais vezes, o menor tempo do dia e o recorde de sempre.
- O ranking fecha todo dia à meia-noite de Brasília. Os 3 primeiros em pontos de cada faixa, no solo e na equipe, ganham Lembranças
  (linha `premio`) à meia-noite, se estiverem no jogo, ou quando entrarem naquele dia, e EXP a mais (linha `bonus`, não soma solo com equipe) até a meia-noite seguinte.
  O mais rápido de cada masmorra ganha o título da linha `titulo` pelo mesmo tempo.
- Os 3 primeiros desafios do dia dão 10 Lembranças e deixam o chefe soltar itens; depois só contam para o Mural.
- Dados em `DataServer\Masmorras\`: `dia-<n>.txt`, `recordes.txt` e um arquivo por personagem.
- As janelas mandam os comandos por `PtWeb_CmdChar` (AutoHunt.cpp), direto ao servidor. Digitar na caixa do chat perdia
  um comando sim, outro não.

## Por que assim

- Força, vida e EXP dos monstros: `curva.md` (a EXP acompanha a tabela de níveis, que cresce 6% por nível).
- As contas de porcentagem de EXP (eventos, poções, grupo) passaram para 64 bits: com 32 bits elas estouravam a
  partir do nível 157.
- O sheltom Louver (OS119) não caía em lugar nenhum; agora cai só dos quatro chefes.
