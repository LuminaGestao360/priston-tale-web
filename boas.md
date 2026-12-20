# Kit de boas-vindas

Na primeira vez que um personagem abre o jogo (quando a pagina pede os dados, `/diarias_dados`), o servidor poe os itens de
`Boas.txt` no Distribuidor de Itens e avisa no chat. Fica marcado em `DataServer\Boas\<hash>\<personagem>.txt`, entao e uma vez por
personagem. Padrao: 3 Teleport Core e 1 hora de EXP. Para mudar, edite `Boas.txt` na VPS (vale em ate 5 minutos).
Codigo: SrcServer/Boas.cpp.
