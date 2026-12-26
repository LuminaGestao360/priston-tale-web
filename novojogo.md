# Novo Jogo+ (mapas de UP dificeis, nivel 150 a 200)

Sao 15 mapas antigos (e uma vila) do cliente (`data/Field/old`) ligados de novo, com monstros fortes. Mapa de UP e
uma coisa e masmorra e outra (ver `masmorras.md`). Os conjuntos do nivel 150 a 200 caem nos dois.

| Campo | Mapa | Entra no nivel |
|---|---|---|
| 46, 45, 44 | Jardim da Liberdade, Floresta de Bambu, Floresta Acacia | 145, 149, 154 |
| 64, 63, 62, 61 | Estrada do Vento, Vale da Tranquilidade, Terra do Crepusculo, Floresta dos Espiritos | 145, 149, 154, 159 |
| 48, 49, 50, 51 | Refugio dos Ancioes, Castelo dos Perdidos, Vila Ruinen, Terra Amaldicoada | 159, 163, 168, 173 |
| 52, 54, 55, 56 | Terra Esquecida, Oasis, Campo de Batalha dos Ancioes, Terra Proibida | 177, 181, 185, 189 |
| 53 | Navisko, a vila do deserto (lojas, ferreiro, armazem) | 177 |

A tabela que vale e a `NovoJogo[]` de `[project]/src/field.cpp` (campo e nivel de entrada). Ela tambem
liga os portais entre eles e copia a imagem do nome. O Teleport Core leva ate la (paginas 6 e 7).
A vila 53 fica entre a 52 e a 55: sem ela os mapas 55 e 56 so abriam pelo Teleport Core. O `.spc` dela tem
so os NPCs de vila (os de Bellatra e de quest ficam na Navisko normal).

- `tools/novojogo/gerar.py` escreve os 104 monstros `NJ_<nivel>_<nome>.inf`, os `o_*.ase.spm` e o fim do
  `MonsterLoad.txt`. Depois dele rode sempre
  `python3 tools/conjuntos/aplicar_drops.py '[project]/dist/server/GameServer/Monster'` e, por ultimo, `python3 tools/drops/distribuir.py`.
- Forca, vida e EXP: `curva.md`. EXP 4/5 da dos monstros das masmorras. Chefe em cada mapa a cada 8 horas de relogio.
- `StageSkip.txt` deixa de fora so os mapas antigos que nao sao usados. `MonsterLimit.txt` = 600.
- Vai para a VPS junto com os conjuntos: `tools/conjuntos/atualizar.sh`.
