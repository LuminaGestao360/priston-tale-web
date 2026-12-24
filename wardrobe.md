# Guarda-roupa (visual da armadura)

O personagem pode mostrar outra armadura ou robe no lugar da que está vestindo. A defesa e os atributos continuam sendo os da armadura real.

- Toda armadura ou robe que o personagem veste libera aquele visual.
- No site, o botão **Guarda-roupa** (no celular, **Visual**) abre a lista dos visuais liberados. É só tocar em um para usar.
- Armadura só vai sobre armadura, e robe só vai sobre robe.
- Quando a fantasia está à mostra (tecla T), a fantasia continua tendo prioridade.
- Os outros jogadores veem o visual escolhido.
- **Ocultar capacete** esconde o capacete ou a coroa do personagem. Só muda o visual, e os outros jogadores também veem sem.
- A aba **Asas** do mesmo painel escolhe as asas (`asas.md`).
- No chat, `/visual off` volta para o visual normal.

**Onde fica salvo:** a lista de visuais liberados e o visual escolhido ficam no save do personagem, guardado pelo servidor junto com o resto (campos `dwWardrobe_*` em `record.h`, em um espaço que estava livre). Por isso o guarda-roupa acompanha o personagem em qualquer aparelho. O tamanho do save não mudou e o server.exe atual já guarda esses campos sem alteração. Não precisa recompilar o servidor.

Limites: cabem os itens de número 0 a 127 de cada tipo (o jogo vai até cerca de 80). A liberação é feita pelo jogo do próprio jogador; como só muda o visual, não dá vantagem.

## Ocultar capacete

Neste jogo o capacete e a coroa não são itens: fazem parte da cabeça que o personagem ganha a cada rank (`playmodel.h`, linhas 1 a 3, e os arquivos "d" do 5º rank). Oculto, o jogo carrega no lugar a cabeça simples da classe com o mesmo cabelo (`PtLook_ShownHead`, `playsub.cpp`). Cor do cabelo, olhos e marca continuam.

- `szModelName2` guarda sempre o nome da cabeça verdadeira. Só o arquivo carregado muda, então rank, tintura de cabelo e a conferência do servidor funcionam como antes.
- A escolha é o bit 13 da aparência (`aparencia.md`): vai no save e para os outros jogadores, sem mudar o server.exe.
- Ficam de fora: cabeças de evento, a coroa do dono do castelo e os adornos que são parte do corpo de uma fantasia.
- O site chama `Module._PtWeb_HideHelmet(1 ou 0)`; `Module.ptWardrobe.helmet` diz se aparece (1) ou está oculto (0).

Código: `[project]/src/Wardrobe.cpp`, ligado em `sinRefreshBodyLook` (playsub.cpp) e no chat (netplay.cpp). O site chama `Module._PtWeb_Wardrobe(code)` (0 = visual normal, -1 = só informar o estado) e recebe `Module.ptWardrobeChanged`.
