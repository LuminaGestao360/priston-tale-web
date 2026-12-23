# Casamento

Dois personagens de sexo diferente se casam. Dá laço, visual e um bônus de **EXP** enquanto os dois jogam juntos (pedido do Paulo, 23/12/2026). **Nunca** ouro, drop, dano nem defesa.

- **Sexo**: vem da classe, a mesma divisão dos trajes. Homens: Lutador, Mecânico, Pikeman, Cavaleiro, Mago, Xamã. Mulheres: Arqueira, Atalanta, Sacerdotisa, Assassina, Artista Marcial.
- **Como casar**: os dois online, solteiros, no nível mínimo, em Ricarten ou Pillai e perto um do outro. Um pede, o outro tem 1 minuto para aceitar. Cada um paga a oferenda em Lembranças (o servidor controla esse saldo; o ouro não).
- **Cerimônia**: aviso para o servidor todo e o título "Casado com Fulana" / "Casada com Fulano" passa a aparecer sob o nome. Dá para trocar em "Meus títulos".
- **Divórcio**: qualquer um pode, sozinho e sem custo. Quem pediu espera alguns dias para casar de novo; o outro não espera. Se o par estiver fora, fica sabendo quando voltar. A oferenda não volta.
- **Personagem apagado**: o casamento acaba junto.
- **Contra abuso**: a mesma conta não casa consigo. Um pedido por vez; recusado ou cancelado, só pode repetir para a mesma pessoa depois de 10 minutos; dá para bloquear pedidos.

## Juntos

- **Quando vale**: os dois perto (o mesmo mapa, a menos de 1152 unidades), casados e tendo se mexido nos últimos 5 minutos.
- **Bodas**: Papel, Cristal, Prata, Ouro e Diamante, com 0, 10, 40, 120 e 300 horas juntos. As horas só contam fora das cidades. Dão 5, 6, 7, 8 e 10% de EXP para cada um, dentro do teto de 40% das auras. Bodas nova é anunciada para o servidor todo. Divórcio zera as horas.
- **Efeito**: pétalas, corações e um fio de luz entre os dois, na cor das Bodas (`Love()` em `ptgfx/ptgfx_aura.cpp`). Cada um pode desligar o seu, sem perder o bônus.
- **Ir até o par**: a cada 30 minutos. O servidor recusa se alguém estiver morto, numa arena ou masmorra, ou se o mapa for de nível maior.
- **Casais**: os que têm mais horas juntos, na janela.

## Ajustes: `Casamento.txt` (ao lado do server.exe, lido de novo a cada 5 minutos)

`ligado 0|1`, `nivel 40`, `oferenda 480`, `espera 7` (dias), `exp 5 6 7 8 10` (% de cada Bodas), `horas 10 40 120 300` (para chegar em cada uma), `viagem 30` (minutos). Um arquivo antigo, sem as três últimas, usa esses mesmos valores.

## Onde fica

- `[project]/src/SrcServer/Casamento.cpp`: regras, comandos e as linhas `#PTDAILY|W|...` (lista no começo do arquivo).
- `DataServer\Casamento\casais.txt` (o anterior em `casais.bak`). Só edite com o servidor desligado.
- Título: `Casamento_Title`, chamado em `Titulo.cpp`. Apagar personagem: `Casamento_OnDelete`, em `OnSever.cpp`.
- **Sacerdote do Templo**: `GameServer/NPC/casamento.npc`, com `*텔레포트 10`. O servidor (`Svr_Damge.cpp`) manda `#PTDAILY|W|A` e a página abre a janela, por isso o game.wasm não muda. Ele entra nas cidades por `tools/casamento/npc_casamento.py`: em Ricarten, no alto da ponte estreita; em Pillai, perto da fonte (`npc-cidades.md`).
- Janela: `casamento.js`, no site.

No chat: `/casar <nome>`, `/casar_aceitar`, `/casar_recusar`, `/casar_cancelar`, `/casar_bloquear 0|1`, `/divorciar sim`, `/casar_ir`, `/casar_efeito 0|1`, `/casamento_casais`.

## Atualizar a VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/casamento/atualizar.sh -o /root/casamento.sh && bash /root/casamento.sh
```

Troca o server.exe, põe o `Casamento.txt` (se ainda não houver) e o Sacerdote. Copia antes contas e personagens para `/opt/priston/backup-casamento-<data>` e volta sozinho se o servidor não abrir.
