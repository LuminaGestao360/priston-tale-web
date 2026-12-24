# Guardar o que é do jogador

Três cuidados do servidor (`SrcServer/Guarda.cpp`), sem nada para configurar.

## 1. Arquivos que nunca ficam pela metade
O texto novo vai para `arquivo.new` e só toma o lugar do antigo depois de escrito inteiro. Se o servidor cair no meio, ou o
disco encher, continua valendo o que havia antes. Vale para: gemas e limite diário da Loja, Lembranças, Jornada, Diárias,
Passe, Contratos, Cartas, Ordem (personagem, semana e mês), Título, Masmorras (personagem), apostas do PVP, Asas, Pets,
Novidades, a lista do Distribuidor de Itens e a lista de personagens da conta (ao apagar um).

- Um arquivo novo que guarde progresso: `fp = Guarda_Abrir( szFile )` ... `Guarda_Fechar( fp , szFile )`.
- A **Loja cobra primeiro e entrega depois**. Se não conseguir gravar o saldo, nada muda; se não conseguir entregar, devolve.
- A **Oferenda** grava que o dia foi recebido antes de dar os prêmios.

## 2. Prêmio que não cabe fica guardado
O Distribuidor tem 500 lugares por conta. Antes, o prêmio que não cabia sumia. Agora vai para
`DataServer\Guardados\<nn>\<conta>.txt` (uma linha por item, o mais antigo primeiro), o jogador recebe um aviso, e o
prêmio entra quando houver lugar: a página pede a lista uma vez por minuto (`SendDistribuidor`, em `Boas.cpp`).

- Vale para: Diárias, Oferenda, Contratos, Jornada, Grande Caçada, Ordem (posto e baú do mês) e Criatura rara.
- As Cartas, o Torneio e os kits já esperavam lugar por conta própria. A Loja não vende se não couber.
- O kit de boas-vindas só é marcado como dado quando couber inteiro.
- As 256 pastas de `PostBox\` são criadas sempre que o servidor liga. Antes, se a pasta já existia (ela vem no pacote só com
  6), as outras não eram criadas, e a conta perdia ao sair do jogo o que estava esperando no Distribuidor.
- A lista sempre grava um `0` no lugar da classe vazia. Sem ele, a descrição do item escorregava de coluna a cada entrada no
  jogo e virava senha: depois de entrar duas vezes, o item sumia da janela. Linhas que já estavam assim são consertadas ao ler.
- Prêmio novo: use `Premio_Dar( jogador , codigo , motivo )` no lugar de `rsAddPostBoxItem`.

## 3. Personagem apagado leva o que era dele
Asas, companheiros, Jornada, Ordem, contratos, cartas, título, novidades, masmorras e kits ficam em arquivos com o **nome**
do personagem, e o nome fica livre depois de apagar. Quem criasse outro com o mesmo nome herdava tudo.

- Agora esses arquivos vão para `DataServer\Apagados\<data-hora>-<personagem>\`, com `conta.txt` dizendo de quem era.
- Nada é destruído. Para devolver um personagem, copie cada arquivo de volta: `Asas.txt` vai para
  `DataServer\Asas\<nn>\<personagem>.txt`, e assim por diante (faça isso com o personagem fora do jogo).
- Os pontos da semana e do mês da Ordem saem também. O mural, o Espelho e os nomes eternos ficam: são história.
- O servidor só apaga personagem que é **da conta que pediu**. Antes, o pedido com o nome de outro jogador fechava a lojinha dele.

Marca para o `atualizar.sh`: `GUARDA-1`.
