# Mural dos Guardioes

Para cada mapa da Jornada (Jornada.txt), os personagens que ganham o selo de Ouro entram, em ordem, em
`DataServer\Mural\<mapa>.txt` (nome TAB classe TAB data). O primeiro e o "Primeiro Guardiao", para sempre.
O servidor avisa a todos (aviso do servidor). A janela do jogo (mural.js, aberta pelo botao dentro de "Meus titulos")
pede `/mural_dados` e mostra os 5 primeiros de cada mapa. Codigo: SrcServer/Mural.cpp (gancho em Jornada.cpp).
Atualizar a VPS: tools/mural/atualizar.sh (so server.exe + SDL2.dll).
