# Festas do calendário

A festa começa e termina sozinha, pela data de Brasília, sem reiniciar o `server.exe`. O calendário fica na página (`festas.js` do site); o jogo só mostra. Nada aqui dá prêmio nem fala com o servidor.

| Festa | Quando | O que aparece |
|---|---|---|
| Natal | 1/12 a 6/1 | Mapas de Natal de Ricarten e Pillai (`village-2_xmas.smd`, `pilai_xmas.smd`), gorro nos NPCs e monstros, mais neve |
| Véspera de Ano Novo | 31/12, das 18:00 à meia-noite | Fogos em Ricarten e Pillai a cada 12 s; contagem dos 10 segundos na tela |
| Virada | 1/1, 0:00 a 6:00 | "Feliz 2027!", 10 minutos de fogos sem parar, depois um a cada 6 s |
| Primeira semana | 1/1 às 6:00 até 6/1 | Dois minutos de fogos a cada hora cheia |

## Como funciona

- `Module.ptFesta.natal` (página) é lido no login, em `smTRANSCODE_PT_EVENTS` (`netplay.cpp`), antes do primeiro mapa. Vale o mesmo que a linha `*ENABLE_CHRISTMAS` do `server.ini`: basta um dos dois.
- `Module._PtWeb_Festa(efeito, lado, altura, à frente, som)` solta um fogo (`Festas.cpp`), só dentro de cidade. `lado` e `altura` são a posição na tela, em % do caminho do personagem até a borda, para o fogo aparecer em qualquer zoom, câmera e formato de tela; `à frente` é em unidades do mapa. O número é a ordem de `s_Effects`; efeito novo entra **no fim** da lista.
- Os fogos grandes (`FestaOuro` e os outros) são arquivos `.part` que a página escreve no jogo antes de abrir. Não existem em `data/`.
- Quem já está no jogo quando a data do Natal muda vê o mapa novo no próximo login.

## O que só o servidor faz

O Gorro de Natal que cai dos monstros depende da linha `*ENABLE_CHRISTMAS` no `server.ini` da VPS e de reiniciar o `server.exe`. Os blocos da VPS não mexem no `server.ini`, então a linha do repositório não chega lá sozinha.

## Testar

`?festa=2027-01-01T02:59:40Z` no endereço do jogo faz a página começar naquele momento (hora UTC).
