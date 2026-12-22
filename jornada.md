# Jornada: A Maré do Esquecimento (capítulos de mapas com selos)

Só o servidor muda (server.exe + `Jornada.txt`). A janela é do site (`jornada.js` no eternalpriston).

- Cada personagem tem a sua Jornada. O servidor conta os monstros que ele mata em cada mapa do capítulo. **Todo monstro conta, em qualquer nível**; chefes contam também como chefe.
- Cada mapa dá três selos: **Bronze**, **Prata** e **Ouro** (quantidade de monstros e, nos mapas com chefe, chefes). No primeiro Bronze da vida o jogador recebe o aviso **"Primeiro Selo"**.
- **Capítulo concluído** = Bronze em todos os mapas dele. **Capítulo dominado** = Ouro em todos. Cada um dá os seus prêmios no **Distribuidor de Itens** (título, poções e tempo de EXP).
- Os títulos aparecem por enquanto só na janela da Jornada (o título visível embaixo do nome é um passo seguinte).
- `/jornada` mostra um resumo no chat.

## O arquivo `Jornada.txt` (na pasta do server.exe)

Exemplo pronto em `[project]/dist/server/Jornada.txt` (capítulos 1 a 8, níveis 1 a 145). Em UTF-8. O servidor lê de novo a cada 5 minutos: dá para mudar sem compilar nem reiniciar. Sem o arquivo a Jornada fica desligada ("em breve").

```
capitulo 1 | O Despertar | Níveis 1 a 40 | história curta (até uns 200 caracteres)
mapa fore-1,o_fore-1 | Jardim da Liberdade | 20 150 500 | 0 1 2
premio concluir TITULO | Título: Desperto da Maré
premio concluir BI179 | 2 Poções de EXP (1 hora cada)
premio concluir BI179 | -
premio ouro BI180 | Poção de EXP 100% (1 hora)
```

- `mapa`: nomes do arquivo do mapa (sem pasta e sem extensão; vários separados por vírgula, como a versão antiga `o_...`), nome na janela, monstros para Bronze/Prata/Ouro, chefes para Bronze/Prata/Ouro. O primeiro nome é a chave do progresso: não troque depois de no ar.
- `premio concluir|ouro CODIGO | TEXTO`: CODIGO = item de `GameServer\OpenItem`, ou `TITULO` (sem item). Texto `-` = item contado na linha de cima (não aparece de novo na janela).
- Regras dos limites (capítulos 1 a 8, níveis 1 a 145): 1º mapa 20 / 150 + chefe / 500 + 2 chefes; resto do cap. 1 50 / 250 + chefe / 800 + 2 chefes; cap. 2 150 / 600 + chefe / 1800 + 3 chefes; mapas sem chefe ~30% mais monstros.

## Progresso e janela

- Fica em `DataServer\Jornada\<nn>\<personagem>.txt` (`F` aviso dado, `M chave monstros chefes selo`, `C capítulo concluído dominado`). O selo guardado nunca desce.
- A janela pede os dados junto com as missões (`/diarias_dados`, `Daily.cpp`): depois da linha das missões o servidor manda linhas `#PTDAILY|J|...` (formato no começo de `Jornada_SendData`). Elas têm menos de 8 campos `|`, então a janela de missões antiga as ignora. Por isso o game.wasm não precisa mudar.
- Avisos de selo e capítulo: uma linha `#PTDAILY|J|N|tipo;texto` (a página mostra um destaque) e a mesma frase no chat.

Código: `SrcServer/Jornada.cpp` (`Jornada_OnKill`, chamado onde o abate é creditado em `OnSever.cpp`, ao lado do `Daily_OnKill`).

Limites desta versão: conta só quem recebe o crédito do abate (como as diárias); invocações não contam.

## Atualizar a VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/jornada/atualizar.sh -o /root/jornada.sh && bash /root/jornada.sh
```

Baixa o server.exe da release `server64-latest` e o `Jornada.txt`, faz backup em `/opt/priston/backup-jornada-<data>` e, se a porta 10017 não abrir em 2 minutos, volta tudo sozinho.
