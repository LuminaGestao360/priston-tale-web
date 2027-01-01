# A recepção de quem volta

Quem fica **7 dias ou mais** sem entrar com nenhum personagem da conta recebe, ao voltar:

- as boas-vindas do dragão dele (cada dragão fala do seu jeito), com quantos dias ficou fora;
- um resumo de onde parou: nível, último lugar e o próximo Selo, com o botão para continuar dali;
- **+50% de EXP por 72 horas** de relógio, somado aos outros bônus. A janela aparece uma vez; nas outras entradas, só um aviso com o tempo que falta.

Conta pela **conta**, não pelo personagem: trocar para um personagem parado há um mês não é voltar. Na primeira vez, a conta ainda não tem ficha e vale a última visita do personagem (`novidades.md`).

Os números estão em `Volta.txt`, relido a cada 5 minutos: `ligada 0` desliga tudo. Foram escolhidos pelo Claude, para ajustar.

## Onde está
- `SrcServer/Volta.cpp` (servidor; a linha para a página está no começo) e `VoltaConta.h` (contas). `Novidades.cpp` avisa quando o personagem entra, quando vira o dia e em que mapa de caça ele está.
- Ficha: `DataServer\Volta\<nn>\<conta>.txt`. Registro: evento `voltou`, com os dias fora.
- Página: `volta.js` no site. Comando: `/volta_vista`.
- O programa do navegador não muda.
- Teste das contas: `tools/volta/teste.cpp`. Marca no `server.exe`: `#PTDAILY|VOL|S|`. Na VPS: `tools/cidades/atualizar.sh`.
