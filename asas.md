# Asas

Asas nas costas do personagem. São **só visuais**: não dão atributo nem bônus (os bônus são das auras, `auras.md`). O jogador escolhe na aba **Asas** do Guarda-roupa; quem está no mesmo mapa vê.

| Nº | Asas | Quem pode usar |
|---|---|---|
| 1 | Asas de Folha | nível 40 |
| 2 | Asas de Andorinha | nível 80 |
| 3 | Asas de Cristal | nível 120 |
| 4 | Asas da Estrela | Estrela da Classe |
| 5 | Asas do Castelo | clã dono do Bless Castle |
| 6 | Asas de Brasa | clãs nº 1 a 3 do SOD |
| 7 | Asas da Masmorra | Top 3 do dia das Masmorras |
| 8 | Asas da Glória | campeão da classe no Torneio |
| 9 | Asas do Mestre | contas `*GM_ACCOUNT` (que podem usar todas) |

- As de nível são para sempre. As de conquista valem enquanto a conquista valer: a regra é conferida toda vez que as asas são mostradas. Se a conquista voltar, a escolha volta sozinha.
- A escolha fica em `DataServer\Asas\NN\<personagem>.txt` (um número). Nada entra no save do personagem.
- Chat: `/asas_dados` e `/asa_usar N` (0 = sem asas). As duas respondem `#PTDAILY|S|escolhida|máscara|40|80|120`; o bit n da máscara diz se as asas n estão liberadas.
- As asas vão junto com a aura: `#PTAURA|personagem|aura|asas`. Um jogo antigo lê só a aura, e um servidor antigo não manda as asas: os dois continuam funcionando. Quem troca vê na hora; os outros, em até 20 segundos.
- Código do servidor: `SrcServer/Asas.cpp`. Nomes e níveis também estão no site (`src/game-page-site/wardrobe.js`).

## O desenho

- `ptgfx/ptgfx_aura.cpp`: desenho original, só por código, na mesma chamada de desenho das auras e com os mesmos limites (os 12 mais próximos; os 4 primeiros completos).
- `auravisual.cpp`, `PtAura_Body`: chamada por `smCHAR::Draw` logo depois do corpo, lê os ossos do quadro (quadril, pescoço e braços), por isso as asas acompanham andar, correr, atacar e montaria. Correndo, elas se fecham para trás. Morto ou invisível não mostra asas.
- Configurações > Auras vale para as duas: Sem auras, Leves ou Completas.
- `Module._PtWeb_WingPreview(n)` mostra as asas n só na tela do próprio jogador (o "experimentar" do Guarda-roupa); 0 volta às reais.
