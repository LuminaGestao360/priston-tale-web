# Festas do calendário

A festa começa e termina sozinha, pela data de Brasília, sem reiniciar o `server.exe`. O calendário fica na página (`festas.js` do site); o jogo só mostra. Nada aqui dá prêmio nem fala com o servidor.

| Festa | Quando | O que aparece |
|---|---|---|
| Contagem do fim de ano | 1/12 a 31/12 às 18:00 | Um aviso por visita, na cidade, com os dias que faltam |
| Véspera de Ano Novo | 31/12, das 18:00 à meia-noite | Fogos em Ricarten e Pillai a cada 12 s; contagem dos 10 segundos na tela |
| Virada | 1/1, 0:00 a 6:00 | "Feliz 2027!", 10 minutos de fogos sem parar, depois um a cada 6 s |
| Primeira semana | 1/1 às 6:00 até 6/1 | Dois minutos de fogos a cada hora cheia |

## Como funciona

- `Module._PtWeb_Festa(efeito, lado, altura, à frente, som)` solta um fogo (`Festas.cpp`), só dentro de cidade. `lado` e `altura` são a posição na tela, em % do caminho do personagem até a borda, para o fogo aparecer em qualquer zoom, câmera e formato de tela; `à frente` é em unidades do mapa. O número é a ordem de `s_Effects`; efeito novo entra **no fim** da lista.
- Os fogos grandes (`FestaOuro` e os outros) são arquivos `.part` que a página escreve no jogo antes de abrir. Não existem em `data/`.

## Natal

O calendário não liga mais o Natal (o dono pediu para tirar em 25/12/2026). O jogo ainda sabe mostrá-lo: a linha `*ENABLE_CHRISTMAS` do `server.ini` (ou `Module.ptFesta.natal` na página) troca os mapas de Ricarten e Pillai (`village-2_xmas.smd`, `pilai_xmas.smd`), põe gorro nos NPCs e monstros, traz mais neve e a queda do Gorro de Natal. No repositório a linha está comentada. Na VPS, `tools/natal/desligar.sh` comenta a linha e reinicia o `server.exe`.

## Testar

`?festa=2027-01-01T02:59:40Z` no endereço do jogo faz a página começar naquele momento (hora UTC).
