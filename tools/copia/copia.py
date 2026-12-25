#!/usr/bin/env python3
"""Copia diaria das contas para o Google Drive do dono (copia.md). So le os arquivos do jogo, nunca os muda.

  copia.py enviar            junta as contas, manda e baixa de volta para conferir
  copia.py lista             o que ha no Drive
  copia.py baixar [INICIO]   baixa a mais nova (ou a que comeca com INICIO) para /opt/priston/copia/baixadas
"""
import base64, fcntl, hashlib, io, json, os, secrets, sys, tarfile, tempfile, time, urllib.request

DIR = os.environ.get('PRISTON_DIR', '/opt/priston')
CASA = os.path.join(DIR, 'copia')
PARTE = 20 * 1024 * 1024        # o Google aceita ate 50 MB por pedido, e o base64 cresce um terco
SOLTOS = 5 * 1024 * 1024


def chave():
    f = os.path.join(CASA, 'chave')
    if not os.path.exists(f):
        with os.fdopen(os.open(f, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), 'w') as fp:
            fp.write(secrets.token_hex(32))
    return open(f).read().strip()


def pedir(**p):
    url = open(os.path.join(CASA, 'endereco')).read().strip()
    p['chave'] = chave()
    erro = None
    for vez in range(4):
        if vez:
            time.sleep(float(os.environ.get('COPIA_ESPERA', 15)) * vez)
        try:
            q = urllib.request.Request(url, json.dumps(p).encode(), {'Content-Type': 'application/json'})
            with urllib.request.urlopen(q, timeout=400) as r:
                texto = r.read()
        except OSError as e:
            erro = str(e)
            continue
        try:
            r = json.loads(texto)
        except ValueError:
            erro = 'o Google respondeu uma pagina, nao a copia (o acesso precisa ser "Qualquer pessoa")'
            continue
        if r.get('ok'):
            return r
        erro = r.get('erro')
        if erro == 'ja existe':     # a resposta da vez anterior se perdeu; a conferencia do fim diz se esta inteira
            return r
        if erro in ('chave', 'nome', 'acao', 'nao achei'):
            break
    if erro == 'chave':
        erro = 'este endereco ja pertence a outra instalacao (copia.md, "Trocar de VPS")'
    raise SystemExit('ERRO: ' + str(erro))


def juntar(destino):
    """Tudo o que e dos jogadores: DataServer, PostBox (Distribuidor) e os arquivos pequenos soltos na pasta."""
    itens = []
    for n in sorted(os.listdir(DIR)):
        c = os.path.join(DIR, n)
        if n.lower() in ('dataserver', 'postbox') and os.path.isdir(c):
            itens.append(n)
        elif os.path.isfile(c) and n.lower().endswith(('.txt', '.dat')) and os.path.getsize(c) <= SOLTOS:
            itens.append(n)
    if not any(n.lower() == 'dataserver' for n in itens):
        raise SystemExit('ERRO: nao achei a pasta DataServer')
    n = 0
    with tarfile.open(destino, 'w:gz', dereference=True) as t:
        def por(c, nome):
            nonlocal n
            if os.path.isdir(c):
                for f in sorted(os.listdir(c)):
                    por(os.path.join(c, f), nome + '/' + f)
                return
            for vez in range(3):    # o jogo continua ligado: um arquivo pode estar sendo trocado bem agora
                try:
                    with open(c, 'rb') as fp:
                        info = t.gettarinfo(arcname=nome, fileobj=fp)
                        dados = fp.read()
                    break
                except FileNotFoundError:
                    time.sleep(0.2)
            else:
                return
            info.size = len(dados)
            t.addfile(info, io.BytesIO(dados))
            n += 1
        for i in itens:
            por(os.path.join(DIR, i), i)
    return n


def buscar(inicio, pasta):
    """Baixa as partes da copia, junta e devolve o caminho do .tgz."""
    nomes = pedir(acao='lista')['nomes']
    copias = sorted({x.rsplit('.p', 1)[0] for x in nomes if x.startswith(inicio)})
    if not copias:
        raise SystemExit('ERRO: nao achei essa copia no Drive')
    f = os.path.join(pasta, copias[-1])
    with os.fdopen(os.open(f, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'wb') as fp:
        for x in sorted(x for x in nomes if x.startswith(copias[-1] + '.p')):
            r = pedir(acao='baixar', nome=x)
            b = base64.b64decode(r['dados'])
            if hashlib.md5(b).hexdigest() != r['md5']:
                raise SystemExit('ERRO: a copia baixou incompleta, tente de novo')
            fp.write(b)
    return f


def soma(f):
    h = hashlib.sha256()
    with open(f, 'rb') as fp:
        for b in iter(lambda: fp.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def enviar():
    with tempfile.TemporaryDirectory(dir=CASA) as t:
        base = time.strftime('contas-%Y-%m-%d-%H%M%S.tgz')
        f = os.path.join(t, base)
        n = juntar(f)
        with open(f, 'rb') as fp:
            for i in range(100):
                b = fp.read(PARTE)
                if not b:
                    break
                pedir(acao='guardar', nome='%s.p%02d' % (base, i), md5=hashlib.md5(b).hexdigest(), dados=base64.b64encode(b).decode())
            else:
                raise SystemExit('ERRO: a copia passou de 2 GB')
        volta = os.path.join(t, 'volta')
        os.mkdir(volta)
        if soma(buscar(base, volta)) != soma(f):
            raise SystemExit('ERRO: a copia no Drive nao ficou igual')
        pedir(acao='fim')
        print('Copia guardada no Drive e conferida: %s, %d arquivos, %.1f MB' % (base, n, os.path.getsize(f) / 1e6))


def main():
    os.makedirs(CASA, mode=0o700, exist_ok=True)
    trava = open(os.path.join(CASA, 'trava'), 'w')
    fcntl.flock(trava, fcntl.LOCK_EX)
    acao = sys.argv[1] if len(sys.argv) > 1 else ''
    if acao == 'enviar':
        enviar()
    elif acao == 'lista':
        print('\n'.join(pedir(acao='lista')['nomes']))
    elif acao == 'baixar':
        d = os.path.join(CASA, 'baixadas')
        os.makedirs(d, mode=0o700, exist_ok=True)
        print('Baixada em ' + buscar(sys.argv[2] if len(sys.argv) > 2 else 'contas-', d) + '. Nada no jogo mudou.')
    else:
        raise SystemExit(__doc__)


main()
