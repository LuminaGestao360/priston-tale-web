# Guarda-roupa (visual da armadura)

O personagem pode mostrar outra armadura ou robe no lugar da que está vestindo. A defesa e os atributos continuam sendo os da armadura real.

- Toda armadura ou robe que o personagem veste libera aquele visual.
- No site, o botão **Guarda-roupa** (no celular, **Visual**) abre a lista dos visuais liberados. É só tocar em um para usar.
- Armadura só vai sobre armadura, e robe só vai sobre robe.
- Quando a fantasia está à mostra (tecla T), a fantasia continua tendo prioridade.
- Os outros jogadores veem o visual escolhido.
- A aba **Asas** do mesmo painel escolhe as asas (`asas.md`).
- No chat, `/visual off` volta para o visual normal.

**Onde fica salvo:** a lista de visuais liberados e o visual escolhido ficam no save do personagem, guardado pelo servidor junto com o resto (campos `dwWardrobe_*` em `record.h`, em um espaço que estava livre). Por isso o guarda-roupa acompanha o personagem em qualquer aparelho. O tamanho do save não mudou e o server.exe atual já guarda esses campos sem alteração. Não precisa recompilar o servidor.

Limites: cabem os itens de número 0 a 127 de cada tipo (o jogo vai até cerca de 80). A liberação é feita pelo jogo do próprio jogador; como só muda o visual, não dá vantagem.

Código: `[project]/src/Wardrobe.cpp`, ligado em `sinRefreshBodyLook` (playsub.cpp) e no chat (netplay.cpp). O site chama `Module._PtWeb_Wardrobe(code)` (0 = visual normal, -1 = só informar o estado) e recebe `Module.ptWardrobeChanged`.
