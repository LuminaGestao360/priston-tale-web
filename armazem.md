# Armazém com 3 abas

A aba 1 é o armazém de sempre, livre para todos. As abas 2 e 3 têm 100 espaços cada e são liberadas para contas GM (para sempre), pelo Passe do Viajante (as duas) ou avulsas na Loja (`ABA2` / `ABA3`, 30 dias cada). Quem decide é o servidor, em um lugar só: `Vip_AbaLiberada` (`SrcServer/Vip.cpp`, ver `vip.md`).

## Regras
- **Venceu**: nada é apagado. A aba vira só retirada: dá para tirar os itens, não dá para guardar.
- Ouro só na aba 1. Poções não entram nas abas 2 e 3.
- Quem já estava com a janela aberta quando a aba venceu termina aquela troca (até 1 hora depois de abrir).
- As abas são da **conta**, como o armazém sempre foi.

## Arquivos (na pasta do servidor)
- Aba 1: `DataServer\warehouse\<n>\<conta>.war` (mesmo arquivo e mesmo formato de antes; saves antigos continuam valendo).
- Abas 2 e 3: `DataServer\warehouse2\` e `DataServer\warehouse3\`, mesmo formato.
- `DataServer\ArmazemDiario\`: existe só durante um salvamento (ver abaixo).
- `LogDebug\Armazem.log`: tudo que o servidor recusou ou recuperou, com conta, personagem e aba.

O backup da VPS precisa levar as pastas `warehouse2` e `warehouse3` junto com a `warehouse`.

## Como um item não some nem duplica
O navegador manda a aba quando a janela fecha (ou troca de aba) e, logo depois, o personagem.
1. O servidor confere a aba e a guarda na memória. Ainda não grava.
2. Quando chega o personagem dessa mesma troca, grava os dois juntos. Se a conexão cair antes, nenhum dos dois muda.
3. Antes de gravar, anota a troca no diário. Se o servidor cair no meio, na próxima vez que ligar ele compara o personagem gravado com a anotação e completa a troca ou a desfaz.

O servidor recusa (e desconecta) quando a aba vem com item que não é do jogador, item repetido ou já guardado em outra aba, ouro ou poção nas abas 2 e 3, depósito em aba não liberada, aba que não foi aberta ou dados com defeito. Código: `SrcServer/Armazem.cpp`.

## Mensagens entre o jogo e o servidor
- Pedir a aba: `smTRANSCODE_OPEN_WAREHOUSE`, `WParam` = 1, 2 ou 3 (0 = aba 1, jogo antigo).
- `TRANS_WAREHOUSE.dwTemp`: `[0]` aba; `[1]` bit 0 = o servidor tem abas, bits 1 a 3 = a aba aceita depósito; `[2]` e `[3]` = vencimento das abas 2 e 3 (segundos UNIX, -1 = para sempre, 0 = nunca teve); `[4]` = hora do servidor. No arquivo tudo fica zero.
- Jogo novo com servidor antigo: só aparece a aba 1. Jogo antigo com servidor novo: usa só a aba 1.

## Na VPS

`tools/armazem/atualizar.sh` põe tudo num reinício só: `server.exe`, a aba Passe da Loja (`Loja.txt`, só se a da VPS ainda não vende as abas), `Vip.txt` e o Casamento. Copia contas, personagens e armazéns antes e volta sozinho se o servidor não abrir.
