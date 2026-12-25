# PVP: Duelo, Arena, Zona de Guerra e Procurado

Tudo no servidor (`SrcServer/Pvp.cpp`); a janela é `pvp.js` no site. Números, horas e prêmios em `Pvp.txt`, relido a cada
minuto. O Torneio dos Campeões é outro sistema (`torneio.md`) e continua igual.

**Regras de justiça, em todos os mapas de PVP:** quem cai não perde EXP, gold nem itens (`IsPkField`, também contra
monstros); bônus de asas, pets, auras e trajes desligados (`sinCostumeBonus_Here`); prêmio é honra, sem equipamento forte;
ninguém é atacado fora da Zona de Guerra sem aceitar.

- **Duelo** (nível 10): convite a qualquer jogador (45 s para responder; recusou, só depois de 1 min). Os dois vão para a
  arena, 10 s de preparo, 3 min de luta; sem queda, vence quem tiver mais % de vida; empate não tem vencedor e a aposta volta. Voltam ao lugar exato. Aposta opcional até 1 milhão.
- **Arena** (nível 40): fila por faixa (40-59, 60-79, 80-99, 100-119, 120-139, 140+), 1x1 ou 3x3 (10 quedas ou 5 min; grupo
  fica do mesmo lado). Quem não pode ir na hora fica na fila sem ser chamado; se a partida é cancelada por causa de um, os outros voltam para a frente da fila. +20 / -10 pontos; a mesma conta só pontua 3 vezes por dia. Bronze, Prata 200, Ouro 500, Campeão = 1º da
  faixa com Ouro. Temporada = mês; no fim, Lembranças (5 partidas no mínimo) e título por um mês.
- **Zona de Guerra** (18h e 23h, 40 min): níveis 40-99 em Ricarten Esquecida, 100+ no Castelo Esquecido. +40% EXP, +50% drops,
  +30% gold. Queda = 10 pontos (2 se a vítima for 15 níveis abaixo). Chefe 10 min depois de abrir. Um minuto depois de fechar todos vão à cidade.
- **Procurado**: 5 quedas seguidas sem cair. Aviso geral, título, lugar no mapa de todos da zona, recompensa 50 a 150
  Lembranças. Não sai pela janela até cair ou fechar; se fugir com pergaminho ou caindo a conexão, perde o título em 10 segundos.

## Mapas
94 = Rival Ground deslocado (`tools/pvp/arena.py`), para não misturar com o Torneio (83). 70 e 67 são cópias antigas sem portão;
saíram do `StageSkip.txt`. Monstros, chefes e pontos: `tools/pvp/gerar.py` (`GUERRA_*.inf`). Os nomes dos chefes ficam também em `Zone[]` no Pvp.cpp.

## Aposta
O servidor pede (`#PTAPOSTA|valor|partida`), o jogo do jogador tira o gold e manda `smTRANSCODE_GIVEMONEY` com a partida em
`LParam`. O que foi pago fica em `DataServer/Pvp/apostas.txt` até o fim: cancelou ou o servidor caiu, volta para quem pagou.

## GM
`/guerra_ensaio` abre a Zona de Guerra por 15 min (chefe 1 min depois), `/guerra_parar` fecha. Estão no Painel GM.
