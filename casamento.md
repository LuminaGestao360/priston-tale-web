# Casamento

Dois personagens de sexo diferente se casam. Dá laço e visual: **nunca** EXP, ouro, drop, dano nem defesa (regra do dono: não quebrar a economia).

- **Sexo**: vem da classe, a mesma divisão dos trajes. Homens: Lutador, Mecânico, Pikeman, Cavaleiro, Mago, Xamã. Mulheres: Arqueira, Atalanta, Sacerdotisa, Assassina, Artista Marcial.
- **Como casar**: os dois online, solteiros, no nível mínimo, em Ricarten ou Pillai e perto um do outro. Um pede, o outro tem 1 minuto para aceitar. Cada um paga a oferenda em Lembranças (o servidor controla esse saldo; o ouro não).
- **Cerimônia**: aviso para o servidor todo e o título "Casado com Fulana" / "Casada com Fulano" passa a aparecer sob o nome. Dá para trocar em "Meus títulos".
- **Divórcio**: qualquer um pode, sozinho e sem custo. Quem pediu espera alguns dias para casar de novo; o outro não espera. Se o par estiver fora, fica sabendo quando voltar. A oferenda não volta.
- **Personagem apagado**: o casamento acaba junto.
- **Contra abuso**: a mesma conta não casa consigo. Um pedido por vez; recusado ou cancelado, só pode repetir para a mesma pessoa depois de 10 minutos; dá para bloquear pedidos.

## Ajustes: `Casamento.txt` (ao lado do server.exe, lido de novo a cada 5 minutos)

`ligado 0|1`, `nivel 40`, `oferenda 480`, `espera 7` (dias).

## Onde fica

- `[project]/src/SrcServer/Casamento.cpp`: regras, comandos e as linhas `#PTDAILY|W|...` (lista no começo do arquivo).
- `DataServer\Casamento\casais.txt` (o anterior em `casais.bak`). Só edite com o servidor desligado.
- Título: `Casamento_Title`, chamado em `Titulo.cpp`. Apagar personagem: `Casamento_OnDelete`, em `OnSever.cpp`.
- **Sacerdote do Templo**: `GameServer/NPC/casamento.npc`, com `*텔레포트 10`. O servidor (`Svr_Damge.cpp`) manda `#PTDAILY|W|A` e a página abre a janela, por isso o game.wasm não muda. Ele entra nas cidades por `tools/casamento/npc_casamento.py`: em Ricarten, no alto da ponte estreita; em Pillai, perto da fonte (`npc-cidades.md`).
- Janela: `casamento.js`, no site.

No chat: `/casar <nome>`, `/casar_aceitar`, `/casar_recusar`, `/casar_cancelar`, `/casar_bloquear 0|1`, `/divorciar sim`.

## Atualizar a VPS

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/casamento/atualizar.sh -o /root/casamento.sh && bash /root/casamento.sh
```

Troca o server.exe, põe o `Casamento.txt` (se ainda não houver) e o Sacerdote. Copia antes contas e personagens para `/opt/priston/backup-casamento-<data>` e volta sozinho se o servidor não abrir.
