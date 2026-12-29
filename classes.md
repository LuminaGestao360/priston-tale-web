# As 11 classes

Parte 6 da Bíblia do jogo: skills em percentual, um papel para cada classe e uma habilidade própria, o **Dom**.

## As contas
- **Skill de ataque** = % do ataque de quem bate (`sinbaram/ClassesTabela.h`; Mago, Sacerdotisa e Xamã usam o Poder Mágico, que sai do cajado, do Espírito e do Talento). Os números fixos antigos saíram.
- **Cura** = % da vida de quem recebe: Healing até 18%, Grand Healing até 12%.
- **Buff de ataque** = %. Dois buffs não somam: vale o maior (até 20%).
- **Criatura invocada** = % do dono (vida e ataque), e nunca menos do que tinha.
- **Corte de vida** (Extinction, Soul Sucker, Vis Tenus): no máximo 1% da vida do chefe e 8 golpes.
- **Atordoar** jogador: no máximo 2 segundos. Chefe não atordoa: enche a barra de Quebra.
- Duração, distância e área das skills não mudaram.

## Antes e depois
Dano por segundo da melhor skill de cada classe contra um monstro, com set e aging iguais. É a **conta de `tools/classes/gerar.py`**, não uma medição com o jogo aberto.

| Classe | antes, nível 100 | depois | antes, nível 200 | depois |
|---|---|---|---|---|
| Lutador | 2288 | 2347 | 22155 | 20357 |
| Mecânico | 3537 | 2335 | 29368 | 20321 |
| Arqueira | 1253 | 2350 | 12057 | 20303 |
| Pikeman | 3165 | 2354 | 30386 | 20390 |
| Atalanta | 1675 | 2356 | 13991 | 20378 |
| Cavaleiro | 1994 | 2337 | 18049 | 20335 |
| Mago | 2401 | 2345 | 5698 | 20213 |
| Sacerdotisa | 975 | 2344 | 2260 | 20257 |
| Assassina | 2581 | 2350 | 19213 | 20353 |
| Xamã | 1658 | 2351 | 4381 | 20325 |
| Artista | 2280 | 2337 | 17358 | 20297 |

No nível 200 a classe mais forte matava 13 vezes mais rápido que a mais fraca. Agora a diferença é de 1%.
Entre jogadores vale ainda o `Pvp.txt`, por cima.

## A Quebra
Todo chefe tem uma barra. Golpe de skill enche, e as sete classes que controlam (Arqueira, Pikeman, Mago, Sacerdotisa, Assassina, Xamã e Artista) enchem o dobro. Cheia, o chefe cai por 8 segundos e todos batem o dobro. Cada queda pede mais que a anterior. Um Elo (`elos.md`) também enche.

## Os Dons
Nascem no posto 2 da Ordem e crescem nos postos 4, 6, 8 e 10. Entre jogadores, metade. Na Arena e no Torneio não valem.

| Classe | Dom | O que faz |
|---|---|---|
| Lutador | Brecha | o alvo recebe 8% a mais de todos, 10 s |
| Mecânico | Conserto | escudo de 10% da vida no grupo, 15 s |
| Arqueira | Guizo | marca o alvo: 8% a mais de crítico nele, 15 s. Sem alvo, avisa de criatura rara |
| Pikeman | Passo Firme | puxa os monstros em volta |
| Atalanta | Primeira Luz | velocidade de ataque no grupo, 15 s |
| Cavaleiro | Ninguém Passa | fica com metade do dano de um aliado, 8 s |
| Mago | Chama Antiga | o alvo fica fraco a um elemento, 30%, 15 s |
| Sacerdotisa | Lembrança Emprestada | quem cairia fica com 20% da vida; espera de 5 minutos |
| Assassina | Olho na Névoa | interrompe, e bate 30% mais em quem está quase caindo |
| Xamã | Mesa Posta | o alvo bate 10% menos, e a mana do grupo volta. Sem alvo, aponta um segredo |
| Artista | A Pausa | a barra de Quebra enche o dobro, 10 s |

Falta da Bíblia: a velocidade de andar do grupo pela Talaria e a Assassina atravessar o mapa sem ser vista (hoje só o Vanish).

## Refazer as skills
Cada personagem tem uma volta de graça dos pontos de skill (janela do Dom, ou `/refazer_skills`). Fica anotado em `DataServer\Classes\refeitas.txt`.

## Onde está
- `SrcServer/Classes.cpp` (servidor), `sinbaram/ClassesConta.h` (as contas), `dist/server/Classes.txt` (números, relidos a cada 5 minutos).
- **Desligar:** `ligada 0` no `Classes.txt` devolve as contas antigas em 5 minutos. `dom 0`, `quebra 0` e `refazer 0` desligam só essas partes. (As dicas das skills no jogo continuam mostrando os percentuais.)
- **Classe fraca ou forte demais:** mude a linha dela no `Classes.txt`. Skill por skill: `tools/classes/dados.json` e `python3 tools/classes/gerar.py`, e recompilar.
- No jogo: dicas das skills em `sinbaram/ClassesDica.h`, ficha em `sinInvenTory.cpp`, cura em `SkillSub.cpp`, linhas `#PTDOM|` em `netplay.cpp`.
- Janela: `dom.js` no site, linhas `#PTDAILY|DOM|`.
- Testes: `tools/classes/teste.cpp` e `python3 tools/classes/gerar.py --conferir`.
- Marca no `server.exe`: `#PTDAILY|DOM|`.
