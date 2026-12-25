# Contratos dos NPCs

Nove NPCs que eram so decoracao (Ian, Rucia, Owen, Fraud, Celina, Alma Errante, Skadi, Jin, Cacador de Cobras) agora abrem uma janela de contratos.

- Servidor: `SrcServer/Contratos.cpp` (listas, janelas, entrega) e `SrcServer/Missoes.cpp` (o que se vive no mapa, e os Marcos), configuracao em `Contratos.txt` (npc / contrato, formato descrito no topo do arquivo de codigo).
- Cada NPC `.NPC` tem `*telep` 21..29 que o cliente (`netplay.cpp`) manda abrir `Module.ptOpenContratos(N)`.
- NPCs 31 (Stella) e 32 (Flautista Noa): o servidor avisa a pagina, sem passar pelo `netplay.cpp` (`npc-cidades.md`). Os guardas e moradores usam 33 a 52. Use 53 em diante para NPC novo, menos 151 a 161, que são das Ordens. Limites em `Contratos.h`: 64 NPCs e 256 contratos.
- Janela: `contratos.js` no site. Maximo 3 contratos ativos; repetiveis diarios/semanais; premio vai para a caixa postal.
- Opcionais no fim da linha: contrato que precisa vir antes e mapas onde os abates contam (a quest do Cavalo usa os dois, `montarias.md`).
- VPS: `tools/aventura/atualizar.sh`.

## Missões que se vivem no mapa

O campo TIPO (o 15º) diz o que se faz. Sem ele, é caçar, como sempre.

| TIPO | O que o jogador faz | Falas (16º campo, separadas por `;`) |
|---|---|---|
| `achar` | chega a tantos lugares, um depois do outro, com cruz no mapa | uma por lugar |
| `pista P` | P% dos monstros largam uma pista (ninguém espera mais de 3 vezes o normal); com todas, procura um lugar sem cruz, só com frio, morno e quente | uma por pista, mais a do lugar |
| `levar N` | entrega em mãos ao NPC N | uma |
| `defender` | fica num círculo por tantos segundos enquanto os monstros do mapa vêm. Sair 6 segundos ou cair perde o lugar | uma |
| `duelo Monstro = Nome` | luta com quem espera no lugar. Monstro é o nome que o jogo usa (`conferir.py` confere). Um monstro comum vira um campeão que vale 8 dele, e não solta item | uma |

- **Lugares:** ninguém escreve coordenadas. O servidor escolhe entre os pontos onde nascem monstros, pelo número do contrato: o mesmo para todos, então amigos vão juntos. O que repete todo dia muda de lugar com o dia.
- **Grupo:** defesa e duelo valem para todos os que estão perto com a mesma missão.
- **Escolha:** o 17º campo é `texto 1 / texto 2 / CÓDIGOS da 2`. Ela fica guardada para sempre. Outro contrato pode pedir `ID:1` ou `ID:2` no campo que diz o que vem antes, e a linha `fala NPC | ID:2 | texto` muda o que o NPC diz.
- **`lugar NPC | MAPA | X | Z | ONDE`:** faz o botão "Ir" da janela levar até ele.
- Prêmio `LEMBRANCAS:N` vai direto para a conta.
- `/contratos_dados 0`: o que ele carrega e quem tem missão nova para o nível dele.
- GM: `/contrato_gm ID` aceita qualquer missão e, repetido, faz um passo dela.
- Depois de mexer no arquivo: `python3 tools/contratos/conferir.py`. Ele confere tamanhos (contam letras com acento em dobro), mapas, monstros, códigos e a ordem da história.

## Marcos do Mundo

`Marcos.txt`: um lugar estranho em cada um dos 64 mapas da Jornada. Não tem cruz. O painel do Guia diz que há algo por perto, e o botão "Olhar em volta" (`/marco_olhar`) acha. Cada um dá Lembranças e um pouco de EXP, e a cada 8 a Força do Mundo sobe 0,5% (`marcos` em `Forca.txt`). O número de um marco nunca muda: fica guardado no personagem (linha 90001 do arquivo dele em `DataServer/Contratos`).

**EXP de aventura:** o último campo do contrato (o 14º, depois de MAPAS) é a porcentagem do nível que ele dá. Ver `aventura.md`.
