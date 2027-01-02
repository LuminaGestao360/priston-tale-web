# Guerra do Castelo

A guerra de clãs do Castelo de Bless (mapa 33). **Vem desligada**: sem o dia e a hora marcados pelo GM, nada acontece
e o jogador não vê nada.

## Como ligar e desligar

Painel GM, Eventos (ou os comandos):

| Comando | O que faz |
| --- | --- |
| `/castelo_marcar DIA HORA [MINUTO]` | Liga a guerra da semana. Dia 0 é domingo, 6 é sábado; hora de Brasília. |
| `/castelo_desligar` | Desliga a guerra da semana. Uma que já esteja em andamento segue. |
| `/castelo_ensaio [MINUTOS]` | Guerra de teste agora. No fim o dono e a agenda voltam a ser os de antes. |
| `/castelo_parar` | Termina a guerra em andamento. |

A guerra dura 120 minutos. A duração, o teto do imposto e os preços ficam em `[project]/dist/server/Castelo.txt`, lido
a cada 5 minutos, sem reiniciar.

## Como é

1. O portão cai, depois os seis cristais, depois a torre. Atacar vale pontos para o clã.
2. Com a torre no chão, o clã com mais pontos fica com o castelo. Se ela aguentar até o fim, o dono continua.
3. O dono escolhe, na "Mesa do dono", o imposto das lojas (0 a 10%), a bênção do clã, os guardas e o elemento dos
   cristais. O imposto e a bênção novos começam às 4h de Brasília; guardas e cristais saem do ouro do clã.
4. O imposto de cada compra entra no ouro do clã dono, e só o líder saca.

## Arquivos

- `SrcServer/Castelo.cpp`: agenda, linhas `#PTDAILY|CAS|...` da página, mesa do dono, saque e imposto. As linhas e os
  comandos estão descritos no começo do arquivo.
- `DataServer\Castelo\agenda.txt` e `estado.txt`: a agenda e o que passa por um reinício. A guerra que caiu no meio
  continua, com o tempo que falta.
- `MonsterLoad.txt`: o portão, a torre e os cristais precisam estar na lista, senão ficam de fora do limite de
  monstros e a guerra começa sem eles.
- Os guardas são achados pelo código de som, e monstros do New Game+ usam o mesmo: vale a primeira ficha da lista.
- A tela é `castelo.js`, no repositório do site. Sem ela o jogo ainda desenha o placar antigo.

## Publicar

O server.exe e os dados entram com o `tools/cidades/atualizar.sh`, que já leva os arquivos da guerra (`marca CASTELO-1`).
