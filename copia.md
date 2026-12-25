# Cópia diária das contas, fora da VPS

Todo dia, por volta das 5h, a VPS junta tudo o que é dos jogadores e manda para o Google Drive do dono. O jogo continua ligado.

- **O que vai**: `DataServer`, `PostBox` (Distribuidor) e os `.txt` e `.dat` pequenos soltos em `/opt/priston`.
- **Conferência**: cada cópia é baixada de volta e comparada antes de contar como feita.
- **Quanto fica**: os últimos 30 dias com cópia e a primeira de cada mês por um ano. As outras vão para a lixeira do Drive.
- **Aviso**: mais de 2 dias sem cópia completa, o Google manda um e-mail ao dono.

## Como funciona
`tools/copia/drive.gs` é um script do Google Apps Script na conta do dono, publicado como App da Web. A VPS
(`tools/copia/copia.py`, serviço `priston-copia.timer`) fala com ele. O endereço aceita "Qualquer pessoa", mas só responde a
quem tem a chave: a primeira VPS que fala com ele registra a dela (`/opt/priston/copia/chave`). Pela chave dá para guardar,
listar e baixar, não para apagar. O rclone foi deixado de lado porque o acesso ao Google que vem nele está para ser desligado.

## Na VPS
- Instalar: `tools/copia/instalar.sh` (pede o endereço do App da Web uma vez). Desligar: `bash /root/copia.sh desligar`.
- `python3 /opt/priston/copia/copia.py lista` mostra o que há no Drive.
- `python3 /opt/priston/copia/copia.py baixar contas-2026-12-25` baixa a cópia para `/opt/priston/copia/baixadas`, sem mexer no jogo.
- Devolver contas: com o servidor parado, copie do `.tgz` só o que precisa (`tar xzf`) por cima da pasta do jogo.

## Trocar de VPS
Leve o arquivo `chave` e o `endereco` da antiga. Sem eles: no projeto do Apps Script, Configurações do projeto,
Propriedades do script, apague `chave`; a próxima VPS que falar com o endereço registra a dela.
Se a VPS se perder, os arquivos estão na pasta "Copias do Eternal Priston" do Drive: junte as partes com `cat contas-X.tgz.p* > contas-X.tgz`.

## Testado
O programa da VPS e o script juntos, com um substituto local do Google (envio em partes, falha no meio, limpeza, aviso, chave
errada). No Google de verdade a prova é a própria instalação, que só diz PRONTO depois de baixar e comparar.
