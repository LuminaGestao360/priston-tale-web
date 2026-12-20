# Ordens de classe

Cada classe tem uma Ordem. Quem tem nivel 20+ faz o juramento (`/ordem_juramento`, botao na janela da Ordem) e,
cacando, sobe de posto: Iniciado, Companheiro (1000 monstros), Veterano (5000 + 10 chefes), Mestre da Ordem
(20000 + 50 chefes). Cada posto da um titulo sob o nome (Titulo.cpp) e um premio no Distribuidor (Ordem.txt).
Dados: DataServer\Ordem\<hash>\<personagem>.txt. A janela (ordem.js) usa `/ordem_dados` e `/ordem_juramento`.
Codigo: SrcServer/Ordem.cpp. VPS: tools/ordem/atualizar.sh (server.exe, SDL2.dll, Ordem.txt se nao existir).
