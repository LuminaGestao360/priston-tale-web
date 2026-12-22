#!/usr/bin/env python3
r"""NPCs de teste que vendem tudo (Ricarten e Pillai). So para o periodo de teste.

Uso (na VPS, com o servidor PARADO para ligar/desligar):
  python3 npc_teste.py preparar /opt/priston   baixa os .npc e os itens (OpenItem) que faltam; nao mexe nos mapas
  python3 npc_teste.py ligar    /opt/priston [pasta_backup]   poe os 10 NPCs em cada cidade
  python3 npc_teste.py desligar /opt/priston [pasta_backup]   tira todos os NPCs de teste
  python3 npc_teste.py estado   /opt/priston

Os NPCs ficam nos arquivos .spc das cidades (GameServer/Field): 100 registros de 504 bytes
(smTRNAS_PLAYERINFO). Um NPC de teste e reconhecido pelo arquivo GameServer\npc\teste-*.npc.
As posicoes foram tiradas do relevo dos mapas (chao plano, longe de casas e arvores).
"""
import os, sys, struct, shutil, subprocess, urllib.parse

RAW = "https://raw.githubusercontent.com/LuminaGestao360/priston-tale-web/main/%5Bproject%5D/dist/server/GameServer/"
REC, NREC = 504, 100

# arquivo .npc, nome mostrado, modelo (existe nas duas cidades)
NPCS = [
    ("teste-premium1", "[TESTE] Pacotes e EXP", r"char\npc\SN-001\SN-001.ini"),
    ("teste-premium2", "[TESTE] Pets e Status", r"Char\Npc\Hunter\hunter.ini"),
    ("teste-montarias", "[TESTE] Montarias", r"char\npc\Nadia\Nadia.INI"),
    ("teste-fantasias", "[TESTE] Trajes e Robes", r"char\npc\Nadia\Nadia.INI"),
    ("teste-armas", "[TESTE] Cabelos e Tintas", r"char\npc\ji_woo\jiwoo.INI"),
    ("teste-aging", "[TESTE] Pocoes e Pedras", r"char\npc\TN-011\TN-011.ini"),
    ("teste-mix", "[TESTE] Forcas e Cristais", r"char\npc\MN-012\MN-012.INI"),
    ("teste-runas", "[TESTE] Pets e Premios", r"char\npc\tN-014\tN-014.ini"),
    ("teste-armaduras", "[TESTE] Acessorios e Eventos", r"char\npc\ji_woo\jiwoo.INI"),
    ("teste-trajes", "[TESTE] Trajes Especiais", r"char\npc\Nadia\Nadia.INI"),
]

# cidade: arquivo .spc, posicoes (x, z, altura) na mesma ordem dos NPCS.
# No .spc a ordem e x, altura, z (offset 476): veja o pack_into abaixo.
TOWNS = {
  "Ricarten": ("village-2.ase.spc", [
    (-131040,-4469040,52608),
    (-104416,-4469040,52609),
    (-79840,-4469040,52610),
    (-53216,-4469040,52610),
    (-28640,-4469040,52610),
    (-131040,-4499760,52607),
    (-104416,-4499760,52608),
    (-79840,-4499760,52609),
    (-53216,-4499760,52610),
    (-28640,-4499760,52609)]),
  "Pillai": ("pilai.ase.spc", [
    (459424,19263376,138287),
    (484000,19263376,138287),
    (510624,19263376,138287),
    (535200,19263376,138287),
    (459424,19236752,138286),
    (484000,19236752,138287),
    (510624,19236752,138287),
    (535200,19236752,138287),
    (484000,19212176,138493),
    (510624,19212176,138389)]),
}

# itens vendidos -> arquivo em GameServer/OpenItem (baixado se faltar na VPS)
ITEMS = {
    "CA131": "CA131.txt",
    "CA133": "CA133.txt",
    "CA135": "CA135.txt",
    "CA137": "CA137.txt",
    "CA143": "CA143.txt",
    "CA145": "CA145.txt",
    "CA166": "CA166.txt",
    "CA167": "CA167.txt",
    "CA168": "CA168.txt",
    "CA169": "CA169.txt",
    "CA185": "CA185.txt",
    "CA186": "CA186.txt",
    "CA187": "CA187.txt",
    "CA188": "CA188.txt",
    "CA189": "CA189.txt",
    "CA190": "CA190.txt",
    "CA191": "CA191.txt",
    "CA192": "CA192.txt",
    "CA193": "CA193.txt",
    "CA194": "CA194.txt",
    "CA195": "CA195.txt",
    "CA196": "CA196.txt",
    "CA232": "CA232.txt",
    "CA234": "CA234.txt",
    "CA235": "CA235.txt",
    "CA237": "CA237.txt",
    "CA243": "CA243.txt",
    "CA245": "CA245.txt",
    "CA266": "CA266.txt",
    "CA267": "CA267.txt",
    "CA268": "CA268.txt",
    "CA269": "CA269.txt",
    "CA285": "CA285.txt",
    "CA286": "CA286.txt",
    "CA287": "CA287.txt",
    "CA288": "CA288.txt",
    "CA289": "CA289.txt",
    "CA290": "CA290.txt",
    "CA291": "CA291.txt",
    "CA292": "CA292.txt",
    "CA293": "CA293.txt",
    "CA294": "CA294.txt",
    "CA295": "CA295.txt",
    "CA296": "CA296.txt",
    "CA507": "CA507.txt",
    "CA508": "CA508.txt",
    "CA509": "CA509.txt",
    "CA510": "CA510.txt",
    "CA511": "CA511.txt",
    "CA512": "CA512.txt",
    "CA515": "CA515.txt",
    "CA516": "CA516.txt",
    "CA517": "CA517.txt",
    "CA518": "CA518.txt",
    "CA519": "CA519.txt",
    "CA520": "CA520.txt",
    "CA521": "CA521.txt",
    "CA522": "CA522.txt",
    "CA523": "CA523.txt",
    "CA524": "CA524.txt",
    "CA531": "CA531.txt",
    "CA532": "CA532.txt",
    "CA533": "CA533.txt",
    "CA534": "CA534.txt",
    "CA547": "CA547.txt",
    "CA548": "CA548.txt",
    "CA607": "CA607.txt",
    "CA608": "CA608.txt",
    "CA609": "CA609.txt",
    "CA610": "CA610.txt",
    "CA611": "CA611.txt",
    "CA612": "CA612.txt",
    "CA615": "CA615.txt",
    "CA616": "CA616.txt",
    "CA617": "CA617.txt",
    "CA618": "CA618.txt",
    "CA619": "CA619.txt",
    "CA620": "CA620.txt",
    "CA621": "CA621.txt",
    "CA622": "CA622.txt",
    "CA623": "CA623.txt",
    "CA624": "CA624.txt",
    "CA631": "CA631.txt",
    "CA632": "CA632.txt",
    "CA633": "CA633.txt",
    "CA634": "CA634.txt",
    "CA647": "CA647.txt",
    "CA648": "CA648.txt",
    "CA549": "CA549.txt",
    "CA550": "CA550.txt",
    "CA551": "CA551.txt",
    "CA552": "CA552.txt",
    "CA553": "CA553.txt",
    "CA554": "CA554.txt",
    "CA555": "CA555.txt",
    "CA556": "CA556.txt",
    "CA557": "CA557.txt",
    "CA558": "CA558.txt",
    "CA559": "CA559.txt",
    "CA560": "CA560.txt",
    "CA561": "CA561.txt",
    "CA562": "CA562.txt",
    "CA563": "CA563.txt",
    "CA564": "CA564.txt",
    "CA565": "CA565.txt",
    "CA566": "CA566.txt",
    "CA567": "CA567.txt",
    "CA568": "CA568.txt",
    "CA569": "CA569.txt",
    "CA570": "CA570.txt",
    "CA571": "CA571.txt",
    "CA572": "CA572.txt",
    "CA573": "CA573.txt",
    "CA574": "CA574.txt",
    "CA575": "CA575.txt",
    "CA576": "CA576.txt",
    "CA577": "CA577.txt",
    "CA578": "CA578.txt",
    "CA649": "CA649.txt",
    "CA650": "CA650.txt",
    "CA651": "CA651.txt",
    "CA652": "CA652.txt",
    "CA653": "CA653.txt",
    "CA654": "CA654.txt",
    "CA655": "CA655.txt",
    "CA656": "CA656.txt",
    "CA657": "CA657.txt",
    "CA658": "CA658.txt",
    "CA659": "CA659.txt",
    "CA660": "CA660.txt",
    "CA661": "CA661.txt",
    "CA662": "CA662.txt",
    "CA663": "CA663.txt",
    "CA664": "CA664.txt",
    "CA665": "CA665.txt",
    "CA666": "CA666.txt",
    "CA667": "CA667.txt",
    "CA668": "CA668.txt",
    "CA669": "CA669.txt",
    "CA670": "CA670.txt",
    "CA671": "CA671.txt",
    "CA672": "CA672.txt",
    "CA673": "CA673.txt",
    "CA674": "CA674.txt",
    "CA675": "CA675.txt",
    "CA676": "CA676.txt",
    "CA677": "CA677.txt",
    "CA678": "CA678.txt",
    "BC101": "BC101.txt",
    "BC102": "BC102.txt",
    "BC103": "BC103.txt",
    "BC104": "BC104.txt",
    "BC105": "BC105.txt",
    "BC106": "BC106.txt",
    "BC107": "BC107.txt",
    "BC108": "BC108.txt",
    "BC109": "BC109.txt",
    "BC110": "BC110.txt",
    "BC111": "BC111.txt",
    "BC112": "BC112.txt",
    "BC113": "BC113.txt",
    "BC114": "BC114.txt",
    "BC115": "BC115.txt",
    "BC116": "BC116.txt",
    "BC124": "BC124.txt",
    "BC127": "BC127.txt",
    "BI101": "BI101.txt",
    "BI102": "BI102.txt",
    "BI103": "BI103.txt",
    "BI104": "BI104.txt",
    "BI105": "BI105.txt",
    "BI106": "BI106.txt",
    "BI107": "BI107.txt",
    "BI108": "BI108.txt",
    "BI109": "BI109.txt",
    "BI110": "BI110.txt",
    "BI111": "BI111.txt",
    "BI112": "BI112.txt",
    "BI113": "BI113.txt",
    "BI115": "BI115.txt",
    "BI116": "BI116.txt",
    "BI117": "BI117.txt",
    "BI118": "BI118.txt",
    "BI119": "BI119.txt",
    "BI120": "BI120.txt",
    "BI121": "BI121.txt",
    "BI122": "BI122.txt",
    "BI123": "BI123.txt",
    "BI124": "BI124.txt",
    "BI125": "BI125.txt",
    "BI126": "BI126.txt",
    "BI127": "BI127.txt",
    "BI128": "BI128.txt",
    "BI129": "BI129.txt",
    "BI130": "BI130.txt",
    "BI131": "BI131.txt",
    "BI132": "BI132.txt",
    "BI133": "BI133.txt",
    "BI134": "BI134.txt",
    "BI136": "BI136.txt",
    "BI137": "BI137.txt",
    "BI138": "BI138.txt",
    "BI139": "BI139.txt",
    "BI140": "BI140.txt",
    "BI141": "BI141.txt",
    "BI143": "BI143.txt",
    "BI144": "BI144.txt",
    "BI145": "BI145.txt",
    "BI146": "BI146.txt",
    "BI147": "BI147.txt",
    "BI148": "BI148.txt",
    "BI149": "BI149.txt",
    "BI150": "BI150.txt",
    "BI151": "BI151.txt",
    "BI152": "BI152.txt",
    "BI153": "BI153.txt",
    "BI154": "BI154.txt",
    "BI155": "BI155.txt",
    "BI160": "BI160.txt",
    "BI161": "BI161.txt",
    "BI162": "BI162.txt",
    "BI163": "BI163.txt",
    "BI164": "BI164.txt",
    "BI165": "BI165.txt",
    "BI166": "BI166.txt",
    "BI167": "BI167.txt",
    "BI168": "BI168.txt",
    "BI169": "BI169.txt",
    "BI170": "BI170.txt",
    "BI171": "BI171.txt",
    "BI172": "BI172.txt",
    "BI177": "BI177.txt",
    "BI178": "BI178.txt",
    "BI179": "BI179.txt",
    "BI180": "BI180.txt",
    "BI181": "BI181.txt",
    "BI182": "BI182.txt",
    "BI183": "BI183.txt",
    "BI184": "BI184.txt",
    "BI185": "BI185.txt",
    "BI186": "BI186.txt",
    "BI187": "BI187.txt",
    "BI188": "BI188.txt",
    "BI189": "BI189.txt",
    "BI190": "BI190.txt",
    "BI191": "BI191.txt",
    "BI192": "BI192.txt",
    "BI201": "BI201.txt",
    "BI202": "BI202.txt",
    "BI203": "BI203.txt",
    "BI204": "BI204.txt",
    "BI205": "BI205.txt",
    "BI206": "BI206.txt",
    "BI207": "BI207.txt",
    "BI208": "BI208.txt",
    "BI209": "BI209.txt",
    "BI210": "BI210.txt",
    "BI211": "BI211.txt",
    "BI212": "BI212.txt",
    "BI213": "BI213.txt",
    "BI214": "BI214.txt",
    "BI215": "BI215.txt",
    "BI216": "BI216.txt",
    "BI217": "BI217.txt",
    "BI218": "BI218.txt",
    "BI219": "BI219.txt",
    "BI220": "BI220.txt",
    "BI221": "BI221.txt",
    "BI222": "BI222.txt",
    "BI223": "BI223.txt",
    "BI224": "BI224.txt",
    "BI225": "BI225.txt",
    "DA102": "da102.txt",
    "DA103": "da103.txt",
    "DA104": "da104.txt",
    "DA105": "da105.txt",
    "DA106": "da106.txt",
    "DA107": "da107.txt",
    "DA108": "da108.txt",
    "DA109": "da109.txt",
    "DA110": "da110.txt",
    "DA111": "_Uo_Royal Suit.txt",
    "DA112": "da112.txt",
    "DA113": "da113.txt",
    "DA114": "da114.txt",
    "DA115": "da115.txt",
    "DA116": "da116.txt",
    "DA117": "da117.txt",
    "DA118": "DA118.txt",
    "DA119": "DA119.txt",
    "DA120": "DA120.txt",
    "DA121": "DA121.txt",
    "DA122": "DA122.txt",
    "DA123": "DA123.txt",
    "DA124": "DA124.txt",
    "DA125": "DA125.txt",
    "DA131": "da131.txt",
    "DA132": "da132.txt",
    "DA133": "da133.txt",
    "DA134": "da134.txt",
    "DA135": "DA135.txt",
    "DA136": "DA136.txt",
    "DA137": "DA137.txt",
    "DA138": "DA138.txt",
    "DA139": "da139.txt",
    "DA140": "da140.txt",
    "DA141": "da141.txt",
    "DA142": "da142.txt",
    "DA143": "DA143.txt",
    "DA144": "DA144.txt",
    "DA145": "DA145.txt",
    "DA146": "DA146.txt",
    "DA147": "DA147.txt",
    "DA148": "da148.txt",
    "DA149": "DA149.txt",
    "DA150": "DA150.txt",
    "DA151": "DA151.txt",
    "DA152": "DA152.txt",
    "DA154": "DA154.txt",
    "DA155": "DA155.txt",
    "DA202": "da202.txt",
    "DA203": "da203.txt",
    "DA204": "da204.txt",
    "DA205": "da205.txt",
    "DA206": "da206.txt",
    "DA207": "da207.txt",
    "DA208": "da208.txt",
    "DA209": "da209.txt",
    "DA210": "da210.txt",
    "DA211": "da211.txt",
    "DA212": "da212.txt",
    "DA213": "da213.txt",
    "DA214": "da214.txt",
    "DA215": "da215.txt",
    "DA216": "da216.txt",
    "DA217": "da217.txt",
    "DA218": "DA218.txt",
    "DA219": "DA219.txt",
    "DA220": "DA220.txt",
    "DA221": "DA221.txt",
    "DA222": "DA222.txt",
    "DA223": "DA223.txt",
    "DA224": "DA224.txt",
    "DA225": "DA225.txt",
    "DA231": "da231.txt",
    "DA232": "da232.txt",
    "DA233": "da233.txt",
    "DA234": "da234.txt",
    "DA235": "DA235.txt",
    "DA236": "DA236.txt",
    "DA237": "DA237.txt",
    "DA238": "DA238.txt",
    "DA239": "da239.txt",
    "DA240": "da240.txt",
    "DA241": "da241.txt",
    "DA242": "da242.txt",
    "DA243": "DA243.txt",
    "DA244": "DA244.txt",
    "DA245": "DA245.txt",
    "DA246": "DA246.txt",
    "DA247": "DA247.txt",
    "DA248": "da248.txt",
    "DA249": "DA249.txt",
    "DA250": "DA250.txt",
    "DA251": "DA251.txt",
    "DA252": "DA252.txt",
    "DA254": "DA254.txt",
    "DA255": "DA255.txt",
    "DB115": "db115.txt",
    "DB116": "db116.txt",
    "DB117": "db117.txt",
    "DB118": "db118.txt",
    "DB119": "db119.txt",
    "DB120": "db120.txt",
    "DB121": "db121.txt",
    "DB122": "db122.txt",
    "DB123": "DB123.txt",
    "DB130": "db130.txt",
    "DB131": "DB131.txt",
    "DG115": "DG115.txt",
    "DG116": "DG116.txt",
    "DG117": "DG117.txt",
    "DG118": "DG118.txt",
    "DG119": "DG119.txt",
    "DG120": "DG120.txt",
    "DG121": "DG121.txt",
    "DG122": "DG122.txt",
    "DG123": "DG123.txt",
    "DS115": "DS115.txt",
    "DS116": "DS116.txt",
    "DS117": "DS117.txt",
    "DS118": "DS118.txt",
    "DS119": "DS119.txt",
    "DS120": "DS120.txt",
    "DS121": "DS121.txt",
    "DS122": "DS122.txt",
    "DS123": "DS123.txt",
    "FO101": "FO101.txt",
    "FO102": "FO102.txt",
    "FO103": "FO103.txt",
    "FO104": "FO104.txt",
    "FO105": "FO105.txt",
    "FO106": "FO106.txt",
    "FO107": "FO107.txt",
    "FO108": "FO108.txt",
    "FO109": "FO109.txt",
    "FO110": "FO110.txt",
    "FO111": "FO111.txt",
    "FO112": "FO112.txt",
    "FO113": "FO113.txt",
    "FO121": "FO121.txt",
    "FO122": "FO122.txt",
    "FO123": "FO123.txt",
    "FO124": "FO124.txt",
    "FO125": "FO125.txt",
    "FO126": "FO126.txt",
    "FO127": "FO127.txt",
    "FO128": "FO128.txt",
    "FO129": "FO129.txt",
    "FO130": "FO130.txt",
    "FO131": "FO131.txt",
    "GP101": "GP101.txt",
    "GP102": "GP102.txt",
    "GP103": "GP103.txt",
    "GP104": "GP104.txt",
    "GP105": "GP105.txt",
    "GP106": "GP106.txt",
    "GP107": "GP107.txt",
    "GP108": "GP108.txt",
    "GP109": "GP109.txt",
    "GP110": "GP110.txt",
    "GP111": "GP111.txt",
    "GP112": "GP112.txt",
    "GP113": "GP113.txt",
    "GP117": "GP117.txt",
    "GP118": "GP118.txt",
    "GP119": "GP119.txt",
    "GP120": "GP120.txt",
    "GP121": "GP121.txt",
    "OA121": "OA121.txt",
    "OA122": "OA122.txt",
    "OA130": "OA130.txt",
    "OA215": "oa215.txt",
    "OA216": "oa216.txt",
    "OA217": "oa217.txt",
    "OA218": "oa218.txt",
    "OA219": "oa219.txt",
    "OA220": "oa220.txt",
    "OA221": "oa221.txt",
    "OA222": "oa222.txt",
    "OA223": "OA223.txt",
    "OA231": "OA231.txt",
    "OM116": "OM116.txt",
    "OM117": "OM117.txt",
    "OM118": "OM118.txt",
    "OM119": "OM119.txt",
    "OM120": "OM120.txt",
    "OM121": "OM121.txt",
    "OM122": "OM122.txt",
    "OM123": "OM123.txt",
    "OM124": "OM124.txt",
    "OR121": "OR121.txt",
    "OR122": "OR122.txt",
    "OR222": "OR222.txt",
    "OR223": "OR223.txt",
    "OR224": "OR224.txt",
    "OR225": "OR225.txt",
    "OR231": "OR231.txt",
    "OR232": "OR232.txt",
    "OS101": "OS101.txt",
    "OS102": "OS102.txt",
    "OS103": "OS103.txt",
    "OS104": "OS104.txt",
    "OS105": "OS105.txt",
    "OS106": "OS106.txt",
    "OS107": "OS107.txt",
    "OS108": "OS108.txt",
    "OS109": "OS109.txt",
    "OS110": "OS110.txt",
    "OS111": "OS111.txt",
    "OS112": "OS112.txt",
    "OS113": "OS113.txt",
    "OS114": "OS114.txt",
    "OS121": "OS121.txt",
    "OS122": "OS122.txt",
    "OS123": "OS123.txt",
    "OS124": "OS124.txt",
    "OS125": "OS125.txt",
    "OS126": "OS126.txt",
    "OS127": "OS127.txt",
    "OS128": "OS128.txt",
    "OS129": "OS129.txt",
    "PR101": "PR101.txt",
    "PR102": "PR102.txt",
    "PR103": "PR103.txt",
    "PR104": "PR104.txt",
    "PR105": "PR105.txt",
    "PR106": "PR106.txt",
    "PR107": "PR107.txt",
    "PR108": "PR108.txt",
    "PR201": "PR201.txt",
    "PR202": "PR202.txt",
    "PR203": "PR203.txt",
    "PR204": "PR204.txt",
    "PR205": "PR205.txt",
    "PR206": "PR206.txt",
    "PR207": "PR207.txt",
    "PR208": "PR208.txt",
    "PR212": "PR212.txt",
    "PR213": "PR213.txt",
    "PR214": "PR214.txt",
    "PR301": "PR301.txt",
    "PR302": "PR302.txt",
    "PR303": "PR303.txt",
    "PR304": "PR304.txt",
    "PR305": "PR305.txt",
    "PR306": "PR306.txt",
    "PR307": "PR307.txt",
    "PR308": "PR308.txt",
    "PR312": "PR312.txt",
    "PR313": "PR313.txt",
    "PR314": "PR314.txt",
    "PR401": "PR401.txt",
    "PR402": "PR402.txt",
    "PR403": "PR403.txt",
    "PR404": "PR404.txt",
    "PR405": "PR405.txt",
    "PR406": "PR406.txt",
    "PR407": "PR407.txt",
    "PR408": "PR408.txt",
    "PR412": "PR412.txt",
    "PR413": "PR413.txt",
    "PR414": "PR414.txt",
    "QW101": "QW101.txt",
    "QW102": "QW102.txt",
    "QW103": "QW103.txt",
    "QW104": "QW104.txt",
    "QW105": "QW105.txt",
    "QW106": "QW106.txt",
    "SD201": "SD201.txt",
    "SD202": "SD202.txt",
    "SD203": "SD203.txt",
    "SD204": "SD204.txt",
    "SD205": "SD205.txt",
    "SD206": "SD206.txt",
    "SE101": "SE101.txt",
    "SE102": "SE102.txt",
    "SE103": "SE103.txt",
    "SE104": "SE104.txt",
    "SP140": "SP140.txt",
    "SP170": "SP170.txt",
    "SP180": "SP180.txt",
    "SP184": "SP184.txt",
    "SP187": "SP187.txt",
    "SP188": "SP188.txt",
    "SP189": "SP189.txt",
    "SP190": "SP190.txt",
    "SP191": "SP191.txt",
    "SP192": "SP192.txt",
    "SP193": "SP193.txt",
    "SP194": "SP194.txt",
    "SP195": "SP195.txt",
    "SP196": "SP196.txt",
    "SP197": "SP197.txt",
    "SP198": "SP198.txt",
    "WA119": "WA119.txt",
    "WA120": "WA120.txt",
    "WA121": "WA121.txt",
    "WA122": "WA122.txt",
    "WA123": "WA123.txt",
    "WC119": "WC119.txt",
    "WC120": "WC120.txt",
    "WC121": "WC121.txt",
    "WC122": "WC122.txt",
    "WC123": "WC123.txt",
    "WD125": "WD125.txt",
    "WD126": "WD126.txt",
    "WD127": "WD127.txt",
    "WD128": "WD128.txt",
    "WD129": "WD129.txt",
    "WH120": "WH120.txt",
    "WH121": "UWH121_Dragon Bone Hammer.txt",
    "WH122": "WH122.txt",
    "WH123": "WH123.txt",
    "WH124": "WH124.txt",
    "WM120": "WM120.txt",
    "WM121": "WM121.txt",
    "WM122": "WM122.txt",
    "WM123": "WM123.txt",
    "WM124": "WM124.txt",
    "WN125": "WN125.txt",
    "WN126": "WN126.txt",
    "WN127": "WN127.txt",
    "WN128": "WN128.txt",
    "WN129": "WN129.txt",
    "WP120": "WP120.txt",
    "WP121": "UWP121_Hellfire Scythe.txt",
    "WP122": "WP122.txt",
    "WP123": "WP123.txt",
    "WP124": "WP124.txt",
    "WR101": "WR101.txt",
    "WR102": "WR102.txt",
    "WR103": "WR103.txt",
    "WR104": "WR104.txt",
    "WR105": "WR105.txt",
    "WR106": "WR106.txt",
    "WR107": "WR107.txt",
    "WR108": "WR108.txt",
    "WR109": "WR109.txt",
    "WS121": "WS121.txt",
    "WS122": "WS122.txt",
    "WS123": "WS123.txt",
    "WS124": "WS124.txt",
    "WS125": "WS125.txt",
    "WS222": "WS222.txt",
    "WS223": "WS223.txt",
    "WS224": "WS224.txt",
    "WS225": "WS225.txt",
    "WS226": "WS226.txt",
    "WT121": "WT121.txt",
    "WT122": "WT122.txt",
    "WT123": "WT123.txt",
    "WT124": "WT124.txt",
    "WT130": "WT130.txt",
    "WV128": "WV128.txt",
    "WV129": "WV129.txt",
    "WV130": "WV130.txt",
    "WV154": "WV154.txt",
    "WV157": "WV157.txt",
}


def find(base, *parts):
    """Caminho existente, ignorando maiusculas/minusculas (Wine nao liga, Linux liga)."""
    cur = base
    for p in parts:
        hit = None
        if os.path.isdir(cur):
            for n in os.listdir(cur):
                if n.lower() == p.lower():
                    hit = n
                    break
        if hit is None:
            return None
        cur = os.path.join(cur, hit)
    return cur


def find_all(base, *parts):
    """Todos os caminhos que batem ignorando maiusculas (pode haver mais de uma copia)."""
    cur = [base]
    for p in parts:
        nxt = []
        for c in cur:
            if os.path.isdir(c):
                nxt += [os.path.join(c, n) for n in sorted(os.listdir(c)) if n.lower() == p.lower()]
        cur = nxt
    return cur


def fetch(pares):
    """Baixa [(endereco, destino)] pelo curl: na VPS ele passa pelo espelho do repositorio (espelho.md)."""
    for i in range(0, len(pares), 100):
        lote = pares[i:i + 100]
        args = ["curl", "-fsSL", "--fail-early", "--retry", "3", "--connect-timeout", "30"]
        for url, dest in lote:
            args += ["-o", dest + ".baixando", url]
        subprocess.run(args, check=True)
        for url, dest in lote:
            if not os.path.getsize(dest + ".baixando"):
                raise RuntimeError("vazio: " + url)
            os.replace(dest + ".baixando", dest)


def preparar(base):
    npcdirs = find_all(base, "GameServer", "NPC")
    itemdir = find(base, "GameServer", "OpenItem")
    if not npcdirs or not itemdir:
        sys.exit("ERRO: nao achei GameServer/NPC ou GameServer/OpenItem em " + base)
    pares = []
    for npcdir in npcdirs:
        for f, _, _ in NPCS:
            pares.append((RAW + "NPC/" + f + ".npc", os.path.join(npcdir, f + ".npc")))
        for f in ("ricarden-store.NPC", "phillay-store.npc"):   # vendedoras de pocao (agora com mana)
            pares.append((RAW + "NPC/" + f, os.path.join(npcdir, f)))
    have = {n.lower() for n in os.listdir(itemdir)}
    novos = 0
    for code, fn in ITEMS.items():
        if True:   # sempre baixa de novo: os precos (Cores 1k, lojas de teste a 0) mudam
            pares.append((RAW + "OpenItem/" + urllib.parse.quote(fn), os.path.join(itemdir, fn)))
            novos += 1
    fetch(pares)
    print("Lojas baixadas: %d NPCs, %d itens novos no OpenItem" % (len(NPCS), novos))


def cstr(b, n):
    b = b[:n - 1]
    return b + b"\0" * (n - len(b))


def is_test(rec):
    if struct.unpack_from("<i", rec, 4)[0] == 0:
        return False
    path = rec[104:168].split(b"\0")[0].lower()
    return b"\\teste-" in path


def mexer(base, modo, backup):
    paths_all = []
    for town, (spc, spots) in TOWNS.items():
        paths = find_all(base, "GameServer", "Field", spc)
        if not paths:
            sys.exit("ERRO: nao achei " + spc)
        paths_all += [(town, spc, spots, p) for p in paths]
    for town, spc, spots, path in paths_all:
        data = bytearray(open(path, "rb").read())
        if len(data) != REC * NREC:
            sys.exit("ERRO: tamanho estranho em " + path)
        recs = [bytearray(data[i * REC:(i + 1) * REC]) for i in range(NREC)]
        before = sum(1 for r in recs if is_test(r))
        if modo == "estado":
            print("%s: %d NPCs de teste em %s" % (town, before, path))
            continue
        removed = 0
        for i, r in enumerate(recs):
            if is_test(r):
                recs[i] = bytearray(REC)
                removed += 1
        added = 0
        if modo == "ligar":
            tpl = None
            for r in recs:
                p = r[104:168].split(b"\0")[0].lower()
                if struct.unpack_from("<i", r, 4)[0] and p.endswith(b"sod_05.npc"):
                    tpl = r
            if tpl is None:
                tpl = next(r for r in recs if struct.unpack_from("<i", r, 4)[0])
            ay = struct.unpack_from("<i", tpl, 492)[0]
            free = [i for i, r in enumerate(recs) if struct.unpack_from("<i", r, 4)[0] == 0]
            if len(free) < len(NPCS):
                sys.exit("ERRO: %s sem espaco para os NPCs" % town)
            for (f, name, model), (x, z, h), slot in zip(NPCS, spots, free):
                r = bytearray(tpl)
                r[8:40] = cstr(name.encode("ascii"), 32)
                r[40:104] = cstr(model.encode("ascii"), 64)
                r[104:168] = cstr(("GameServer\\npc\\" + f + ".npc").encode("ascii"), 64)
                struct.pack_into("<I6i", r, 472, 0, x, h, z, 0, ay, 0)
                recs[slot] = r
                added += 1
        if modo in ("ligar", "desligar"):
            if backup:
                os.makedirs(backup, exist_ok=True)
                bk = os.path.join(backup, os.path.basename(path))
                if not os.path.exists(bk):
                    shutil.copy2(path, bk)
            tmp = path + ".novo"
            with open(tmp, "wb") as fo:
                fo.write(b"".join(recs))
            os.replace(tmp, path)
        now = sum(1 for r in recs if is_test(r))
        print("%s: %d NPCs de teste agora em %s" % (town, now, path))


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("preparar", "ligar", "desligar", "estado"):
        sys.exit(__doc__)
    modo, base = sys.argv[1], sys.argv[2]
    backup = sys.argv[3] if len(sys.argv) > 3 else None
    if modo == "preparar":
        preparar(base)
    else:
        mexer(base, modo, backup)


if __name__ == "__main__":
    main()
