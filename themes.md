# Temas sazonais

O servidor tem quatro temas prontos. Só um fica ligado de cada vez, e quem escolhe é o
`server.ini` (`[project]\dist\server\server.ini`). Hoje o ligado é o **Natal**.

| Tema | Linha no server.ini | Mapas decorados (Ricarten / Pillai) | Clima | Monstros nos campos |
|---|---|---|---|---|
| Natal | `*ENABLE_CHRISTMAS` | `village-2_xmas.smd` / `pilai_xmas.smd` (já existem) | neve | gorro de Papai Noel em todos, drop do Santa Hat |
| Halloween | `*ENABLE_HALLOWEEN` | `village-2_halloween.smd` / `pilai_halloween.smd` (ainda não existem) | névoa violeta, neblina | Pumpkin Head; Pumpkin Titan nos campos de nível 80+ |
| Páscoa | `*ENABLE_EASTER` | `village-2_easter.smd` / `pilai_easter.smd` (ainda não existem) | chuvas de primavera, sem tempestade | Easter Rabie nos campos de nível 50+; Mutant Easter Rabie nos de 90+ |
| Verão | `*ENABLE_SUMMER` | `village-2_summer.smd` / `pilai_summer.smd` (ainda não existem) | sol, às vezes tempestade | monstro melancia |

## Trocar de tema

1. No `server.ini`, coloque `//` na frente do tema ligado (por exemplo `//*ENABLE_CHRISTMAS`).
2. Tire o `//` do tema que você quer (por exemplo `*ENABLE_HALLOWEEN`).
3. Reinicie o `server.exe` (`server_stop.bat` e depois `server_start.bat`). O tema só é lido
   quando o servidor inicia. Os jogadores pegam o tema novo no próximo login.

Se duas linhas ficarem ligadas, vale a última do arquivo. Para desligar todos os temas,
deixe as quatro com `//`.

## Quantidade de monstros do tema

`*SEASON_MONSTERS 15` quer dizer 15 a cada 1000 monstros que nascem nos campos (1,5%).
Use `0` para não ter monstros do tema. Sem a linha, o padrão é 15. O Natal não usa essa
linha: ele continua com o que já tinha.

## Mapas decorados

O jogo procura o mapa do tema ao lado do mapa normal, com o sufixo do tema:
`Field\Ricarten\village-2_halloween.smd`, `Field\forever-fall\pilai_halloween.smd`, e assim
por diante. Se o arquivo não existe, a cidade fica com o mapa normal e o resto do tema
(clima e monstros) funciona do mesmo jeito. Então dá para ligar o Halloween hoje e colocar
as cidades decoradas depois.

Para colocar um mapa decorado:

1. Copie o `.smd` para `[project]\dist\server\Field\...` (o servidor) **e** para `data\Field\...`
   (o site), com o mesmo nome.
2. Copie as texturas que ele usa para a mesma pasta. As de Halloween já estão lá
   (`halloween_pumpkin.bmp`, `halloween_scarecrow.tga`, `halloween_tomb01.bmp` ...).
3. Atualize a lista de arquivos do site:
   `python [project]\src\web\make_manifest.py data data_manifest.txt`
4. Reinicie o `server.exe`.

## Depois de mudar o código

Estes temas precisam do `server.exe` e do `game.wasm` novos (veja o BUILDING.md). O
`game.wasm` antigo entende qualquer tema como Natal, então troque os dois juntos antes de
ligar Halloween, Páscoa ou Verão.
