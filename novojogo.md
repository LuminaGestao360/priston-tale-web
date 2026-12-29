# Novo Jogo+ (mapas de UP dificeis, nivel 150 a 200)

Sao 15 mapas feitos do zero em 26/12/2026 (antes eram copias dos mapas de nivel baixo) e uma vila. Os numeros dos campos,
os arquivos (`o_*`) e os nomes dos mapas continuam os mesmos. Mapa de UP e uma coisa e masmorra e outra (ver `masmorras.md`).
Os conjuntos do nivel 150 a 200 caem nos dois.

| Campo | Mapa | Entra no nivel |
|---|---|---|
| 46, 45, 44 | Jardim da Liberdade, Floresta de Bambu, Floresta Acacia | 145, 149, 154 |
| 64, 63, 62, 61 | Estrada do Vento, Vale da Tranquilidade, Terra do Crepusculo, Floresta dos Espiritos | 145, 149, 154, 159 |
| 48, 49, 50, 51 | Refugio dos Ancioes, Castelo dos Perdidos, Vila Ruinen, Terra Amaldicoada | 159, 163, 168, 173 |
| 52, 54, 55, 56 | Terra Esquecida, Oasis, Campo de Batalha dos Ancioes, Terra Proibida | 177, 181, 185, 189 |
| 53 | Navisko, a vila do deserto (lojas, ferreiro, armazem) | 177 |

A tabela que vale e a `NovoJogo[]` de `[project]/src/field.cpp` (campo e nivel de entrada). Ela tambem
liga os portais entre eles e copia a imagem do nome. O Teleport Core leva ate la (paginas 6 e 7).
A vila 53 fica entre a 51 e a 52. Os portais dela nao estao no modelo do mapa: uma luz marca o lugar (`playmain.cpp`), e as
posicoes ficam em `VILA`, no `gerar.py`. A chegada e na praca; o templo do norte, onde caia antes, nao tem saida. O `.spc` dela tem
so os NPCs de vila (os de Bellatra e de quest ficam na Navisko normal).

## Os mapas

- `python3 tools/novojogo/mapas/gerar.py [mapa ...]` faz tudo de uma vez (uns 20 segundos os 15): o `.smd` do jogo e o do
  servidor, as texturas (`data/Field/old/novo`), o mapa pequeno, os pontos de monstro (`.spp`), o lugar dos NPCs (`.spc`) e
  `[project]/src/NovoMapas.h` (chegada, portais e clima, lidos por `field.cpp`, `weather.cpp` e `playmain.cpp`).
- `temas.py` tem um mapa por bloco: forma, buracos, caminhos, luz, texturas, pecas e clima. `motor.py` faz a malha e grava o
  `.smd`. `pecas.npz` sao pecas dos mapas do proprio jogo (`extrair.py`), sempre com uma textura so: as de duas saem riscadas.
- O chao solido entra 32 unidades antes na lista de celulas de 64 (`motor.grava`). Quem anda consulta a celula dele e a de
  tras: sem isso o personagem e os monstros travam na linha entre duas celulas.
- Os mapas se ligam por portais (`WarpGate`), na ordem de `LIGA` em `gerar.py`. A viagem automatica (`GoRoute`) passa por eles.
- O clima e fixo em cada mapa: cor do ar, nevoa, chuva, cinza, brasa, raio e escuridao.

## Os monstros

- `tools/novojogo/gerar.py` escreve os 105 monstros `NJ_<nivel>_<nome>.inf`, 7 por mapa (enxame, cacador, mago, comum, bruto,
  gigante e chefe), os `o_*.ase.spm`, os nomes com acento no `Nomes.txt` e o fim do `MonsterLoad.txt`. Depois dele rode sempre
  `python3 tools/conjuntos/aplicar_drops.py '[project]/dist/server/GameServer/Monster'` e `python3 tools/drops/distribuir.py`.
- `python3 tools/novojogo/site.py <pasta do site>` leva para o site os chefes da Jornada e a lista de arquivos novos.
- Forca, vida e EXP: `curva.md`. O chefe da a EXP de 4 comuns do nivel dele (`CHEFE_EXP`), mais que o gigante (2,6). EXP 4/5 da dos monstros das masmorras. Chefe em cada mapa a cada 8 horas de relogio.
- `StageSkip.txt` deixa de fora so os mapas antigos que nao sao usados. `MonsterLimit.txt` = 600.
- Vai para a VPS com `tools/novojogo/atualizar.sh`, que tambem tira os monstros `NJ_` antigos. A lista dele e escrita por
  `python3 tools/novojogo/pacote.py`, que se roda por ultimo.
