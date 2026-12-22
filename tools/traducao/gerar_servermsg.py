#!/usr/bin/env python3
"""Gera [project]/src/SrcServer/ServerMsgPT.h: o E_ServerMsg.h (ingles) com cada mensagem trocada pela versao
em portugues do B_ServerMsg.h (as mesmas variaveis srMsg_NNN, mesmos %s/%d). Os nomes de monstros (szMon_*, szMiniMorif...)
ficam em ingles: sao usados para chamar os monstros. Uso: python3 gerar_servermsg.py <pasta src>"""
import re, sys
src = sys.argv[1]
pat = re.compile(r'\s*(?:const )?char\s*\*\s*(\w+)\s*=\s*"((?:[^"\\]|\\.)*)"\s*;')
fm = lambda s: re.findall(r'%[-0-9.]*[a-zA-Z]', s)
def read(p): return open(p, encoding='utf-8-sig').read().replace('\r', '').split('\n')
en = read(src + '/English/e_ServerMsg.h')
br = {}
for l in read(src + '/Brazil/b_ServerMsg.h'):
    m = pat.match(l)
    if m: br[m.group(1)] = m.group(2)
out = ['// ServerMsgPT.h - GERADO por tools/traducao/gerar_servermsg.py (nao edite): mensagens do servidor em portugues.', '']
n = 0
for l in en:
    m = pat.match(l)
    if m and m.group(1).startswith('srMsg_') and m.group(1) in br and fm(m.group(2)) == fm(br[m.group(1)]):
        l = 'char *%s = "%s";' % (m.group(1), br[m.group(1)]); n += 1
    out.append(l)
open(src + '/SrcServer/ServerMsgPT.h', 'w', encoding='utf-8-sig', newline='\r\n').write('\n'.join(out))
print(n, 'mensagens em portugues')
