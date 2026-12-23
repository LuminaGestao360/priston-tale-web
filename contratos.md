# Contratos dos NPCs

Nove NPCs que eram so decoracao (Ian, Rucia, Owen, Fraud, Celina, Alma Errante, Skadi, Jin, Cacador de Cobras) agora abrem uma janela de contratos.

- Servidor: `SrcServer/Contratos.cpp`, configuracao em `Contratos.txt` (npc / contrato, formato descrito no topo do arquivo de codigo).
- Cada NPC `.NPC` tem `*telep` 21..29 que o cliente (`netplay.cpp`) manda abrir `Module.ptOpenContratos(N)`.
- NPCs 31 (Stella) e 32 (Flautista Noa): o servidor avisa a pagina, sem passar pelo `netplay.cpp` (`npc-cidades.md`). Os guardas e moradores usam 33 a 52. Use 53 em diante para NPC novo, menos 151 a 161, que são das Ordens. Limites em `Contratos.cpp`: 48 NPCs e 128 contratos.
- Janela: `contratos.js` no site. Maximo 3 contratos ativos; repetiveis diarios/semanais; premio vai para a caixa postal.
- Opcionais no fim da linha: contrato que precisa vir antes e mapas onde os abates contam (a quest do Cavalo usa os dois, `montarias.md`).
- VPS: `tools/contratos/atualizar.sh`.

**EXP de aventura:** o último campo do contrato (o 14º, depois de MAPAS) é a porcentagem do nível que ele dá. Ver `aventura.md`.
