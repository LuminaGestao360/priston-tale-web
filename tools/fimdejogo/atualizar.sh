#!/bin/bash
# Liga o equipamento de fim de jogo (conjuntos Abyss a Anima) aos monstros dos mapas novos.
# So troca arquivos de monstro e reinicia o servidor (~30 s). Backup em /opt/priston/backup-fimdejogo-<data>.
#   curl -fsSL https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/tools/fimdejogo/atualizar.sh -o /root/fimdejogo.sh && bash /root/fimdejogo.sh
DIR=/opt/priston
cd "$DIR" || { echo "ERRO: nao achei $DIR"; exit 1; }
grep -aq 'DROP-ESCALA-10M' server.exe || { echo "Rode antes o tools/noite/atualizar.sh (programa novo). Nada mudou."; exit 1; }
R=https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server/GameServer/Monster
M=$(ls -d "$DIR"/[Gg]ame[Ss]erver/[Mm]onster | head -1)
[ -d "$M" ] || { echo "ERRO: nao achei a pasta de monstros"; exit 1; }
BK=$DIR/backup-fimdejogo-$(date +%Y%m%d-%H%M%S)
rm -rf /tmp/fdj; mkdir -p "$BK" /tmp/fdj
for n in 122_InjuredDey 122_InjuredKoon 123_InsaneCrios 124_BrokenArhdyra 125_InjuredSathla 126_Igniculus 126_InsaneFaugn 126_LavaArmor 127_InsaneWitchLord 127_LavaArcher 128_Insec 129_Amesyst 129_LavaGolem 129_QuartzBat 130_Korpion 130_LavaGiant 130_Midranda 130_QuartzSaurus 131_Flamo 132_Amonk 132_FlameMaiden 133_UndeadSlave 134_CrystalWraith 134_Tees 134_Toos 135_Aragonian 135_Raeda 136_Grangium 137_Roblanko 138_Oblanko 139_Bydream 139_Perma 139_Sylers 140_Deius 140_Gem 140_Mel 141_Verdom 142_Materum 143_Moros 144_Domina 145_Samsara ; do
  curl -fsSL -o /tmp/fdj/$n.inf $R/$n.inf || { echo "FALHOU O DOWNLOAD de $n, nada mudou"; exit 1; }
  grep -q 'FIM-DE-JOGO' /tmp/fdj/$n.inf || { echo "arquivo $n veio estranho, nada mudou"; exit 1; }
done
for n in /tmp/fdj/*.inf; do b=$(basename $n); [ -f "$M/$b" ] && cp -f "$M/$b" "$BK"/; cp -f $n "$M/$b"; done
echo "Reiniciando o servidor..."
systemctl restart priston
for i in $(seq 1 40); do
  if ss -ltn | grep -q ':10017'; then echo "PRONTO! Servidor no ar em $((i*3))s. $(ls /tmp/fdj | wc -l) monstros atualizados."; exit 0; fi
  sleep 3
done
echo "NAO ABRIU, voltando o anterior..."
cp -f "$BK"/*.inf "$M"/
systemctl restart priston
echo "ANTERIOR DE VOLTA (espere 30s). Mande um print para o Claude."
