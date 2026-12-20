# Ordens de classe

Cada classe tem uma Ordem. Quem tem nivel 20+ faz o juramento (`/ordem_juramento`, botao na janela da Ordem) e,
cacando, sobe de posto: Iniciado, Companheiro (1000 monstros), Veterano (5000 + 10 chefes), Mestre da Ordem
(20000 + 50 chefes). Cada posto da um titulo sob o nome (Titulo.cpp) e um premio no Distribuidor (Ordem.txt).
Dados: DataServer\Ordem\<hash>\<personagem>.txt. A janela (ordem.js) usa `/ordem_dados` e `/ordem_juramento`.
Codigo: SrcServer/Ordem.cpp. VPS: tools/ordem/atualizar.sh (server.exe, SDL2.dll, Ordem.txt se nao existir).

## NPC "Mestre das Ordens"
Modelo existente (Force Master, MN-012), arquivo GameServer/NPC/ordens.npc com `*telepor 9`: o servidor manda o codigo 9
(Svr_Damge.cpp) e o cliente web abre a janela da Ordem (netplay.cpp -> PtWeb_OpenOrdem em AutoHunt.cpp -> Module.ptOpenOrdem).
Posto em Ricarten (-157664,-4469040) e Pillai (434800,19263376) por tools/ordem/npc.sh ligar|desligar (npc_ordem.py).
