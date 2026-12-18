# Guarda-roupa (visual da armadura)

O personagem pode mostrar outra armadura ou robe no lugar da que está vestindo. A defesa e os atributos continuam sendo os da armadura real.

- Toda armadura ou robe que o personagem veste libera aquele visual.
- No site, o botão **Guarda-roupa** (no celular, **Visual**) abre a lista dos visuais liberados. É só tocar em um para usar.
- Armadura só vai sobre armadura, e robe só vai sobre robe.
- Quando a fantasia está à mostra (tecla T), a fantasia continua tendo prioridade.
- Os outros jogadores veem o visual escolhido.
- No chat, `/visual off` volta para o visual normal.

**Protótipo:** a lista de visuais fica salva no navegador, separada por personagem. Ela se perde se o jogador trocar de aparelho. A versão definitiva salva a lista no servidor, e para isso é preciso compilar o server.exe.

Código: `[project]/src/Wardrobe.cpp`, ligado em `sinRefreshBodyLook` (playsub.cpp) e no chat (netplay.cpp). O site chama `Module._PtWeb_Wardrobe(code)` (0 = visual normal, -1 = só informar o estado) e recebe `Module.ptWardrobeChanged`.
