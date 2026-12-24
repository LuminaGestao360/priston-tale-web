# Mensagens do servidor em portugues

- `SrcServer/ServerMsgPT.h` e gerado por `tools/traducao/gerar_servermsg.py` (E_ServerMsg.h com as 66 mensagens `srMsg_NNN` trocadas pelas de B_ServerMsg.h, mesmos %s/%d). `ServerMsg.h` inclui esse arquivo no lugar do ingles. Os nomes de monstros (`szMon_*`) continuam em ingles de proposito: servem para chamar os monstros (`FindMonsterFromName` acha pelo nome da ficha, pelo da tela ou pela tradução).
- Avisos de Bellatra/Ardor (OnSever.cpp) e `*_TEXT_ERROR` de `Bellatra/*.ini` em portugues.
- Vai para a VPS pelo `tools/noite/atualizar.sh`.
- As falas do dragãozinho do nível 1 ao 10 (`data/image/Sinimage/PetData/PetMessage.txt`) estão em português. Ver `cartas.md`.

# Nomes de monstros, NPCs e itens

- O servidor mostra os nomes de `[project]/dist/server/Nomes.txt` (`SrcServer/Nomes.cpp`), lido ao ligar. As fichas de `GameServer/` não mudam: os nomes de dentro continuam sendo a chave das listas de monstros, dos cristais e de Bellatra. Não importa se a ficha está em inglês ou se um script da VPS a trocou: o nome da tela sai do `Nomes.txt`.
- O arquivo é gerado: `python3 tools/nomes/gerar.py <pasta do eternalpriston>`. O dicionário é o `scripts/game-data/pt-BR.json` do site. Com `conferir` no fim, só diz se está em dia. Limite de 31 letras por nome.
- Itens que já estão com os jogadores ficam com o nome antigo de propósito: o nome entra na conta de segurança do item (`playsub.cpp`), e trocá-lo faria o servidor tomar o item por adulterado. Só o que cair ou for comprado depois sai com o nome novo.
- Uma ficha sem nome em inglês usa o `*Name` dela mesma, para não aparecer coreano.
- Bellatra e Ardor leem `Bellatra/*.ini` de novo a cada partida, pelo nome da ficha: `rsMonsterCalled` compara com a chave guardada (`chrMonsterKey`), porque a essa altura o nome já é o da tela.
- Em `Masmorras.txt`, o chefe das linhas `masmorra` é só texto. O das linhas `desafio` chama o monstro e fica como está.
- Vai para a VPS pelo `tools/cidades/atualizar.sh`.
