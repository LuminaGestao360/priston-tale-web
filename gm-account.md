# GM por conta (`*GM_ACCOUNT`)

Atrás do site, todo jogador chega ao server.exe como 127.0.0.1, então GM por IP não funciona.
Com `*GM_ACCOUNT`, só o(s) ID(s) de conta listado(s) conseguem virar admin. **Quem chega pelo site só é GM se a conta dele estiver em `*GM_ACCOUNT`; sem nenhuma linha, ninguém é.**
No servidor de teste do próprio computador (sem o Caddy na frente) nada muda: a conta entra sem precisar da linha.

## Como usar
1. Compile o server.exe (passo a passo em `BUILDING.md`; resumo abaixo) e troque o da VPS/PC.
2. No `server.ini`, acrescente (até 8 linhas):
   ```
   *GM_ACCOUNT lostangelgm
   ```
3. Reinicie o servidor. Só quem entra com o ID `lostangelgm` consegue usar comandos de GM.
4. Só depois disso apague `*GM_CHEATS` e `*DISABLE_BLACKLIST` do server.ini e reinicie de novo.
   (Com `*GM_CHEATS`, o GM usa os comandos de teste, como ouro, nível e itens, sem senha.)
   As contas de `*GM_ACCOUNT` também usam sem senha: /dargemas, /darvip, /near, /call, /where, /kick, /kill,
   /AgingSetting, /set_absorb e o próprio armazém (`RecvCommand`, OnSever.cpp). /load, /insert e /shutdown pedem a senha.
5. Crie a conta entrando uma vez com `lostangelgm` e a sua senha (o servidor cria na primeira entrada).

## Compilar no Windows (resumo)
1. Instale o Visual Studio 2022 Community com "Desenvolvimento para desktop com C++".
2. Abra `[project]\src\PristonTale.sln`, configuração **Release**, plataforma **Win32**, projeto do servidor, Build.
   Ou use o msbuild do `BUILDING.md`.
3. Saída: `[project]\src\bin\ReleaseGL\server.exe`. Pare o servidor (`server_stop.bat`), copie por cima, rode `server_start.bat`.
