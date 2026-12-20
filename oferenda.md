# Oferenda do Santuário e Lembranças

Servidor (SrcServer/Oferenda.cpp). Um arquivo por conta em DataServer\Oferenda\.
- **Lembranças**: 1 por minuto em que a conta matou um monstro, no máximo 480 por dia. Moeda grátis, gasta na aba "Lembrancas" da Loja (Loja.txt, tab `Lembrancas`, preço em Lembranças).
- **Oferenda**: calendário de 7 caixinhas, libera com 10 minutos de caça no dia. Faltou um dia: volta UMA caixinha. Depois da 7ª recomeça na 1ª.
- Prêmios em `Oferenda.txt` (ao lado do server.exe, vale na hora): `DIA CODIGO [QTD]` ou `DIA lembrancas N`.
- Linhas para a página (respondem /diarias_dados): `#PTDAILY|O|S|cur|next|claimed|active|need`, `O|B|lemb|cap`, `O|D|box|code|qty`; resgate pelo chat `/oferenda_receber` -> `O|OK|box|lemb` ou `O|ERR|motivo`.
- Site: oferenda.js (Hub "Eventos"), oferenda-itens.js (ícones reais).
