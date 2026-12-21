# Contratos dos NPCs

Nove NPCs que eram so decoracao (Ian, Rucia, Owen, Fraud, Celina, Alma Errante, Skadi, Jin, Cacador de Cobras) agora abrem uma janela de contratos.

- Servidor: `SrcServer/Contratos.cpp`, configuracao em `Contratos.txt` (npc / contrato, formato descrito no topo do arquivo de codigo).
- Cada NPC `.NPC` tem `*telep` 21..29 que o cliente (`netplay.cpp`) manda abrir `Module.ptOpenContratos(N)`.
- Janela: `contratos.js` no site. Maximo 3 contratos ativos; repetiveis diarios/semanais; premio vai para a caixa postal.
- VPS: `tools/contratos/atualizar.sh`.
