#!/bin/bash
# A primeira hora do jogador novo (primeira-hora.md): nasce com arma, armadura e pocoes, arma nova nos niveis 7 e 10, os
# goblins de nivel 14 saem dos dois primeiros mapas e a caixinha do dia chega no nivel 5. Leva junto as listas do pacote
# lembrancas: quem nao rodou aquele nao precisa mais.
#
# Na VPS, como root:
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/primeira-hora/atualizar.sh -o /root/primeira-hora.sh && bash /root/primeira-hora.sh
#
# Faz backup do que muda em /opt/priston/backup-primeira-hora-<data>. Se a porta 10017 nao abrir em 2 minutos, volta tudo.

DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
U=https://github.com/LuminaGestao360/priston-tale-web/releases/download/server64-latest
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server
BK=$DIR/backup-primeira-hora-$(date +%Y%m%d-%H%M%S)
T=$(mktemp -d /tmp/hora.XXXXXX)
TXT="Oferenda.txt Daily.txt Cacadas.txt Cartas.txt Contratos.txt Jornada.txt Ordem.txt Loja.txt KitNivel.txt"

parar() { pkill -9 -f 'server\.exe'; WINEPREFIX=$DIR/wine wineserver -k 2>/dev/null; sleep 2; }
falhou() { echo "FALHOU ($1), nada mudou."; rm -rf "$T"; exit 1; }
religar() {
  systemctl restart priston
  for i in $(seq 1 40); do ss -ltn | grep -q ':10017' && return 0; sleep 3; done
  return 1
}

echo "1/3 Baixando..."
curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe && curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll || falhou "programa"
certo() { grep -aqF 'PRIMEIRA-HORA' "$T/server.exe" 2>/dev/null; }
for i in $(seq 1 30); do
  certo && break
  [ $i = 1 ] && echo "O programa novo ainda esta sendo gerado. Deixe a janela aberta: eu espero e continuo sozinho (o jogo segue no ar)."
  sleep 30; curl -fsSL --retry 3 -o "$T/server.exe" $U/server.exe; curl -fsSL --retry 3 -o "$T/SDL2.dll" $U/SDL2.dll
done
certo || falhou "o programa novo nao ficou pronto em 15 minutos"
for f in $TXT; do curl -fsSL --retry 3 -o "$T/$f" "$R/$f" || falhou "$f"; done
grep -q '^Lembrancas|BI110|' "$T/Loja.txt" && grep -q '^dia LEMBRANCAS ' "$T/Daily.txt" || falhou "listas estranhas"
grep -q '^0 todas ' "$T/KitNivel.txt" || falhou "KitNivel.txt"
# os dois primeiros mapas, com o nome que o arquivo ja tem aqui
FLD=$(ls -d [Gg]ame[Ss]erver/[Ff]ield 2>/dev/null | head -1); [ -d "$FLD" ] || falhou "pasta dos mapas"
for f in fore-1.ase.spm Forever-Fall-01.ase.spm; do
  D=$(find "$FLD" -maxdepth 1 -iname "$f" | head -1); [ -n "$D" ] || D="$FLD/$f"
  mkdir -p "$T/$FLD"; curl -fsSL --retry 3 -o "$T/$D" "$R/GameServer/Field/$f" || falhou "$f"
  MAPAS="$MAPAS $D"
done

echo "2/3 Parando o servidor (backup em $BK)..."
mkdir -p "$BK"
for f in server.exe SDL2.dll $TXT $MAPAS; do [ -f "$f" ] && cp -f --parents "$f" "$BK"/; done
parar
for f in server.exe SDL2.dll $TXT $MAPAS; do cp -f "$T/$f" "$f"; done

echo "3/3 Ligando o servidor (ate 2 minutos)..."
if religar; then echo "PRONTO! A primeira hora nova esta no ar. Agora aperte Publish no Lovable."; rm -rf "$T"; exit 0; fi
echo "NAO ABRIU, voltando o anterior..."
parar
cp -rf "$BK"/. "$DIR"/
religar && echo "ANTERIOR DE VOLTA. Mande um print para o Claude." || echo "ATENCAO: nao abriu. Mande um print para o Claude."
rm -rf "$T"
