# Encruzilhada dos Mundos: Ricarten e Pillai o ano todo

O jogo é um multiverso, então as duas cidades mostram os outros mundos. Pedido do dono: adornos novos na versão normal, sem data comemorativa. Só enfeite: nada aqui muda o servidor, as passagens, os NPCs ou o relevo.

| Cidade | Adorno | Lugar |
|---|---|---|
| Ricarten | Portal roxo, com aro de pedra, runas e pedras preciosas | Céu atrás do altar de teleporte (734, -20760) |
| Ricarten | Portal do Gelo e Portal do Fogo | Além da ponta dos dois píeres do leste (4075, -17470 e -18272) |
| Ricarten | Astrolábio: três aros girando com planetas em órbita | Acima da torre (1760, -19700) |
| Ricarten | Fonte dos mundos: quatro cristais rodando em volta da máquina e runas na água | Fonte grande (2468, -16664) |
| Ricarten | Seis cristais de luz | Acima dos vasos da ponte |
| Ricarten | Círculos de runas no chão | Praça oeste (-305, -17413) e leste (2532, -17900) |
| Ricarten | Ilhas de Gelo, Fogo, Outono (com cachoeira) e Mar | No céu, em volta da cidade |
| Ricarten | Aeternum, a torre de dez andares, e o Mural dos Heróis (`aeternum.py`, a torre dentro do `mv_ilha_gelo`, o pedestal do Mural é o `mv_ilha_fogo` (a ilha do fogo foi para o `mv_portal_fogo`); ver `torre.md`) | Céu entre os píeres do leste (5150, -17900) e diante da pérgola (3092, -17680) |
| Pillai | Aros e planetas em volta da coluna de luz, runas no chão | Praça central (2149, 75713) |
| Pillai | Portal roxo saindo do buraco | Buraco ao lado da ponte, onde ninguém anda (2254, 74610) |
| Pillai | Portal verde | Céu atrás do portão das asas (2245, 78760) |
| Pillai | Três cristais de luz | Entrada do anfiteatro e coluna de luz do leste |
| Pillai | Ilhas de Gelo, Fogo e Mar | No céu, em volta da cidade |

## Como funciona

- Cada adorno é um modelo `.smd` em `data/Field/Ricarten/mv_*` (os `mv_pi_*` são de Pillai), carregado com `AddStageObject` em `field.cpp`, junto dos `v-ani`. Por isso aparece também no mapa de Natal, sem mexer em `village-2.smd` nem em `pilai.smd` (só `folhagem.py` mexe neles, e só na pintura das copas).
- Modelo assim não tem colisão. Ponha no céu, acima da cabeça, fora da beirada ou como desenho no chão.
- As ilhas usam pedaços dos mapas do próprio jogo (HeartOfFire, Ice, forever-fall, SeaA) e as texturas deles.
- Uma cidade aceita até 64 modelos (`FIELD_STAGE_OBJ_MAX`); Pillai tem 51. O que passar disso some sem aviso.

## Cidades mais vivas

Segundo pedido do dono: melhorar os detalhes das próprias cidades, sem pesar no celular e **sem cara artificial**.

- **Pinturas** (`tools/multiverso/pintura.py`): chão, relva, paredes e telhados de Ricarten, e relva, pedra e trilhas de Pillai. Mesmo nome de arquivo e mesmo tamanho, menos as relvas de 64 pontos, que passaram para 128. Parte sempre da pintura original guardada no git. As pinturas de `forever-fall` também aparecem nos campos de outono em volta de Pillai.
- **Vida** (`tools/multiverso/vida.py`): flores e capim nos canteiros, varais de lanternas e bandeirinhas, borboletas, pássaros, pétalas e folhas de ginkgo. Vai dentro de modelos que o jogo já carregava (`mv_runas_l`, `mv_runas_o`, `mv_fonte`, `mv_portal_roxo`, `mv_pi_runas`, `mv_pi_poco`), então não precisa compilar. Uma pintura só, `mv_vida.tga`.
- Regra de estilo: cores queimadas, flores miúdas em grupos da mesma espécie, tamanhos variados, nada de cor viva nem de desenho que se repete.

## Como mudar

1. Lugar, tamanho ou peça nova: função `tudo()` de `tools/multiverso/multiverso.py`. Rode `python3 tools/multiverso/multiverso.py` (precisa de numpy e pillow).
2. Peça nova também precisa de uma linha em `field.cpp` e de compilar o jogo.
3. Atualize `data_manifest.txt` com `[project]/src/web/manifest_add.py` e, no site, `src/lib/multiverso-manifest.ts`. Sem isso o navegador não acha o arquivo.

O formato do arquivo está explicado em `tools/multiverso/modelo.py`.

## Publicar

Os arquivos novos de `data/` não chegam sozinhos ao servidor. Na VPS, antes de publicar o site (não reinicia nada):

```
curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/multiverso/dados.sh -o /root/multiverso.sh && bash /root/multiverso.sh
```

## Peso

Medido no jogo de teste em tela de celular (844x390), sem placa de vídeo, com e sem os adornos nos mesmos pontos e câmeras: 5 vistas, cada uma com a visão curta e com a longa. O tempo por quadro ficou igual (média de 109 ms com e 112 ms sem, dentro da variação do teste), com 6% mais desenhos e 21% mais triângulos por quadro. São 6,4 MB baixados uma vez só. Falta medir em telefone de verdade.

Cidades mais vivas: mesma medida, nas mesmas vistas. Ricarten ficou em 68 ms por quadro, antes e depois, com 4% mais desenhos e 8% mais triângulos (o total por quadro segue baixo, até 19 mil). Pillai ficou em 83 ms antes e 84 ms depois; essa medida é de antes da troca da pedra e de aumentar as flores. São uns 8 MB baixados uma vez, contando as pinturas que só foram trocadas.

## A noite neon de Ricarten

De noite a cidade inteira recebe luz ciano, rosa e violeta: ruas, paredes, telhados e pessoas, com névoa violeta, aurora no céu e pontos de luz subindo.

- `[project]/src/NoiteNeon.h` (dentro de `weather.cpp`): junta as lâmpadas do mapa (`smLight`) e a lista `NoiteNeonLuzes.h` em uma imagem de 256x256 da cidade vista de cima. O programa de vídeo lê essa imagem uma vez por ponto da tela, então vale em todo nível gráfico e não tem limite de lâmpadas.
- `NoiteNeonLuzes.h` é gerado por `tools/multiverso/neon.py` (`ricarten()`), junto com os fios. Mudou um fio ou letreiro, rode de novo e compile.
- Cores e força: `s_NeonCor` e `NeonSoma` em `NoiteNeon.h`; céu em `s_SkyNeonFS` (`ptgfx_weather.cpp`).
- Os fios de luz são separados por bairro (`_lotes`): com um centro só, sumiam nos gráficos de vista curta.
- A noite vai das 22h às 5h30 do jogo, 6 minutos a cada 19 (`GAME_NIGHT_START`, `GAME_NIGHT_END` em `playmain.h`), no programa e no servidor.

## As três cidades mágicas, de dia e de noite

Pedido do dono: Ricarten, Pillai e Navisko mágicas também de dia, sem comprometer o desempenho. Ele não gosta de rosa: as copas de Ricarten são lilás azulado.

- **Tudo o que é cor fica em uma linha por cidade** na tabela `s_Cidades` de `[project]/src/CidadeMagica.h` (dentro de `weather.cpp`): luz dourada e sombra colorida do sol, céu do dia, o que voa no ar, cores das lâmpadas, névoa, céu da noite e vaga-lumes.
- **Dia**: a luz são duas cores que o clima já multiplicava no mundo (partes claras e partes escuras); o céu é uma passada só por cima do céu do jogo, com as nuvens dele aparecendo; pétalas em Ricarten, folhas douradas em Pillai e areia dourada em Navisko. Em Ricarten sai um arco-íris nos três minutos depois da chuva.
- **Noite**: a mesma imagem de luzes da noite neon, uma por cidade. Ricarten segue neon, Pillai é verde-água com âmbar e Navisko é âmbar com turquesa e céu estrelado. `NoiteNeonLuzes.h` sai de `neon.py` e tem três listas.
- **Clima**: nublado enfraquece o dourado e as folhas ficam; chuva e neve tomam o lugar das folhas; no pôr do sol o céu vai do dourado ao violeta. Nessas três cidades cada volta de dez períodos tem cinco de sol, e no resto do mundo três (`ChangingKind` em `weather.cpp`).
- **Copas** (`tools/multiverso/folhagem.py`): as árvores altas de `village-2.smd` e `pilai.smd` usam pinturas próprias `mv_folha_*`. Nada muda na forma nem na colisão, e as árvores baixas seguem verdes. Parte sempre dos mapas originais guardados no git.
- **Navisko** (`tools/multiverso/navisko.py`): varais de lanternas, panos e cristais, em `mv_na_ruas` e `mv_na_jardim`.
- Nos gráficos Leve e Mínimo não há folhas nem vaga-lumes; luz, céu, copas e enfeites ficam.
- `dados.sh` baixa também os dois mapas e guarda os de antes em `/root/pinturas-antes`.
- **Peso**: medido no jogo de teste a 960x540, sem placa de vídeo, ligando e desligando tudo nos mesmos pontos: de dia Ricarten +2,7%, Pillai +2,7% e Navisko sem diferença além da variação; de noite Ricarten +8,4%, Pillai sem diferença e Navisko +9,3%. O limite combinado é 5% de dia e 10% de noite. As duas primeiras não contam as copas, que têm as mesmas faces de antes. Falta medir em telefone de verdade.
