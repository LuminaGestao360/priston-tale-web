# Masmorras (níveis 145 a 200)

Quatro mapas Laxe Lore que estavam no jogo sem porta e sem monstros. A entrada é a janela "Masmorras" do menu do
site (`masmorras.js` no repositório eternalpriston).

| Nº | Mapa (campo) | Nome | Monstros | Entra com | Chefe | Hora do jogo |
|---|---|---|---|---|---|---|
| 1 | LLCave1 (92) | Ninho dos Lagartos | 145 a 157 | 140 | Najan the Devourer | 2 8 14 20 |
| 2 | LLCave2 (93) | Covil das Feras | 158 a 170 | 153 | Hellbeast | 3 9 15 21 |
| 3 | LLDungeon1 (90) | Salões dos Heróis Esquecidos | 171 a 184 | 166 | Witch of Oblivion | 4 12 20 |
| 4 | LLDungeon2 (91) | Trono de Eragon | 185 a 200 | 180 | Eragon | 0 12 |

Uma hora do jogo dura 48 segundos.

## Arquivos

- `[project]/dist/server/Masmorras.txt`: nome, nível mínimo, ponto de chegada e texto de cada uma. O servidor relê
  a cada 5 minutos.
- `[project]/src/SrcServer/Masmorras.cpp`: `/masmorras_dados` e `/masmorra_entrar ID`. O servidor confere o nível.
- `GameServer/Monster/LL_<nível>_<Nome>.inf`, `GameServer/Field/LL*.ase.spm` e `.spp`: gerados por
  `tools/masmorras/gerar.py`. Mude o gerador, não a saída. Exceção: tudo depois da linha `//CONJUNTOS` de um .inf é
  escrito por outros (os conjuntos 150 a 200) e o gerador preserva.
- `data/char/monster/` e `[project]/dist/server/char/monster/`: 14 modelos vindos do pacote PKDosCria
  (RaGEZONE). As texturas BMP com cabeçalho "AN" foram convertidas para BMP comum, porque o jogo não lê esse formato.
- `tools/masmorras/atualizar.sh`: põe tudo na VPS, com backup e volta automática. As listas `arquivos-*.txt` ao
  lado dizem o que ele baixa: refaça-as se entrar monstro ou modelo novo.

## Por que assim

- A tabela de EXP cresce 6% por nível, então a EXP dos monstros também (3,2 milhões x 1,06^(nível-124)): o número de
  monstros por nível fica igual ao dos mapas anteriores.
- As contas de porcentagem de EXP (eventos, poções, grupo) passaram para 64 bits: com 32 bits elas estouravam a
  partir do nível 157.
- O sheltom Louver (OS119) não caía em lugar nenhum; agora cai só dos quatro chefes.
