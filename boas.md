# Kit de boas-vindas

Na primeira vez que um personagem abre o jogo (quando a pagina pede os dados, `/diarias_dados`), o servidor poe os itens de
`Boas.txt` no Distribuidor de Itens e avisa no chat. Fica marcado em `DataServer\Boas\<hash>\<personagem>.txt`, entao e uma vez por
personagem. Padrao: 3 Teleport Core e 1 hora de EXP. Para mudar, edite `Boas.txt` na VPS (vale em ate 5 minutos).
Codigo: SrcServer/Boas.cpp.

## Kit por nivel (KitNivel.txt)

- Niveis 11 (pocoes), 15 (equipamento) e 20. O do 10 saiu: o do 20 o substitui.
- Nivel 20: arma da classe, armadura, luvas, botas, bracelete e escudo ou orbe, tudo +6 e no spec da propria classe, mais joias e
  o que a linha `20 todas` mandar. `20 ouro 1000000 1` da 1 saco de 1 milhao de ouro (o resto o jogador junta jogando).
- Cada kit e entregue uma vez por personagem (marca `.n<nivel>`) e so esse personagem pode pegar.
- O ouro e entregue uma vez por CONTA (`DataServer\Boas\Contas`), senao daria para criar personagens e juntar ouro.
- Quem ja passou do nivel 20 recebe ao entrar.
- A bolsa guarda ate 100 milhoes de ouro a partir do nivel 20 (`sinMoneyLimit`). O saco que nao couber espera no Distribuidor.

## Distribuidor de Itens

Clicar no NPC manda sempre `#PTDAILY|X|A|`, entao a janela abre mesmo sem nada esperando. Antes so abria quando havia item.
