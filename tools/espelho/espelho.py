#!/usr/bin/env python3
"""Espelho do repositorio do jogo na VPS (espelho.md).

  espelho.py atualizar          busca o que mudou no GitHub e publica o programa do jogo (a cada minuto)
  espelho.py curl <args...>     o que /usr/local/bin/curl chama para os enderecos deste repositorio
  espelho.py chave              cria a chave so de leitura desta VPS e mostra a parte publica
  espelho.py origem <endereco>  troca de onde o espelho busca; so vale se o endereco novo responder
  espelho.py estado             mostra a situacao

Os comandos ja entregues baixam de raw.githubusercontent.com e das releases, sem senha. Com o repositorio
privado esses enderecos respondem 404. O curl daqui entrega os mesmos arquivos a partir do espelho.
"""
import fcntl
import hashlib
import itertools
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.parse

BASE = os.environ.get("ESPELHO_BASE", "/opt/priston/espelho")
PUBLICO = os.environ.get("ESPELHO_PUBLICO", "/opt/priston/data/programa")
CURL = os.environ.get("ESPELHO_CURL", "/usr/bin/curl")
REPO = os.path.join(BASE, "repo.git")
ARQUIVOS = os.path.join(BASE, "arquivos")
CHAVE = os.path.join(BASE, "chave")
ORIGEM_PUBLICA = "https://github.com/LuminaGestao360/priston-tale-web.git"

# github.com, lido de api.github.com/meta
CHAVE_DO_GITHUB = "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOMqqnkVzrm0SdG6UOoqKLsabgH5C9okWi0dh2l9GKJl"

# endereco /play/ -> arquivo no repositorio
PROGRAMA = {
    "game.js": "site-build/game.js",
    "game.wasm": "site-build/game.wasm",
    "sw.js": "sw.js",
    "server_worker.js": "server_worker.js",
}
# baixado inteiro a cada mudanca; o resto (modelos e imagens em data/) so quando alguem pede
ADIANTAR = ["tools", "data_manifest.txt", "[project]/dist/server/GameServer"]
RELEASES = {"server64-latest": "binarios-server64"}     # release -> ramo com os mesmos arquivos
VALIDADE = 10           # segundos em que a ultima busca ainda serve
GUARDAR = 24 * 3600     # copias entregues ao curl
GUARDAR_PROGRAMA = 30 * 24 * 3600
LIVRE = 1500 * 1024 * 1024      # abaixo disto o espelho para: o servidor precisa do disco para gravar personagens
SITE = "https://eternalpriston.lovable.app/play/version.txt"

NOME = r"luminagestao360/priston-tale-web"
RAW = re.compile(r"^https://raw\.githubusercontent\.com/" + NOME + r"/(.+)$", re.I)
RELEASE = re.compile(r"^https://github\.com/" + NOME + r"/releases/download/([^/]+)/([^/?]+)$", re.I)


class Falha(Exception):
    pass


def git(*args, entrada=None):
    env = dict(os.environ, GIT_TERMINAL_PROMPT="0", GIT_SSH_COMMAND=(
        "ssh -i %s -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=15 -o StrictHostKeyChecking=yes"
        " -o UserKnownHostsFile=%s -o ControlMaster=auto -o ControlPath=%s -o ControlPersist=30"
        % (CHAVE, os.path.join(BASE, "github"), os.path.join(BASE, "ssh-%C"))))
    r = subprocess.run(["git", "-C", REPO, *args], input=entrada, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, env=env)
    if r.returncode:
        raise Falha(r.stderr.decode("utf8", "replace").strip()[-300:] or "git " + args[0])
    return r.stdout


def linha(*args):
    return git(*args).decode("utf8", "replace").strip()


def buscar(validade):
    """Traz ramos novos do GitHub, um processo por vez; quem chega depois aproveita a busca do outro."""
    marca = os.path.join(BASE, "ultima-busca")
    with open(os.path.join(BASE, "trava"), "w") as trava:
        fcntl.flock(trava, fcntl.LOCK_EX)
        try:
            if 0 <= time.time() - os.path.getmtime(marca) < validade:
                return
        except OSError:
            pass
        git("fetch", "-q", "--prune", "--no-tags", "--filter=blob:none", "origin", "+refs/heads/*:refs/heads/*")
        with open(marca, "w"):
            pass


def trazer(objetos):
    """Baixa de uma vez os arquivos que ainda nao estao aqui (um por um, o git abriria uma conexao para cada)."""
    objetos = set(objetos)
    if not objetos:
        return
    aqui = git("cat-file", "--batch-all-objects", "--unordered", "--batch-check=%(objectname)").decode().split()
    faltam = sorted(objetos.difference(aqui))
    for i in range(0, len(faltam), 1000):
        git("-c", "fetch.negotiationAlgorithm=noop", "fetch", "-q", "--no-tags", "--filter=blob:none", "origin",
            *faltam[i:i + 1000])


def escrever(objeto, destino):
    """Grava o arquivo por inteiro ou nada."""
    pasta = os.path.dirname(destino)
    os.makedirs(pasta, exist_ok=True)
    dados = git("cat-file", "blob", objeto)
    fd, tmp = tempfile.mkstemp(dir=pasta)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(dados)
        os.chmod(tmp, 0o644)
        os.replace(tmp, destino)
    except BaseException:
        os.unlink(tmp)
        raise


def publicar(desde):
    """data/programa/<commit>/ para cada commit da main depois de "desde" (vazio: todos).

    O site le o programa no commit exato (GAME_COMMIT). Versoes iguais dividem o mesmo arquivo no disco."""
    caminhos = sorted(set(PROGRAMA.values()))
    commits = linha("log", "--format=%H", "refs/heads/main", *(["^" + desde] if desde else [])).split()
    novos = [c for c in commits if not os.path.isdir(os.path.join(PUBLICO, c))]
    if not novos:
        return 0
    planos = {}
    for c in novos:
        achados = {}
        for item in git("ls-tree", "-z", c, "--", *caminhos).split(b"\0"):
            if item:
                meta, nome = item.split(b"\t", 1)
                achados[nome.decode()] = meta.split()[2].decode()
        if len(achados) == len(caminhos):       # antes de existir site-build/ nao ha o que publicar
            planos[c] = achados
    trazer([o for achados in planos.values() for o in achados.values()])
    guardados = os.path.join(PUBLICO, "arquivos")
    for c, achados in planos.items():
        tmp = os.path.join(PUBLICO, ".novo-" + c)
        shutil.rmtree(tmp, ignore_errors=True)
        os.makedirs(tmp)
        for nome, caminho in PROGRAMA.items():
            objeto = achados[caminho]
            unico = os.path.join(guardados, objeto)
            if not os.path.exists(unico):
                escrever(objeto, unico)
            os.link(unico, os.path.join(tmp, nome))
        os.chmod(tmp, 0o755)
        os.rename(tmp, os.path.join(PUBLICO, c))
    return len(planos)


def limpar_programa():
    """Apaga versoes com mais de 30 dias, menos a que o site publicado usa agora. Site sem resposta: nao apaga nada."""
    limite = time.time() - GUARDAR_PROGRAMA
    velhas = [p for p in (os.path.join(PUBLICO, n) for n in os.listdir(PUBLICO) if re.fullmatch(r"[0-9a-f]{40}", n))
              if os.path.getmtime(p) < limite]
    if not velhas:
        return
    r = subprocess.run([CURL, "-fsSL", "-m", "20", SITE], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    em_uso = r.stdout.decode("ascii", "replace").strip()
    if r.returncode or not re.fullmatch(r"[0-9a-f]{12}", em_uso):
        return
    for p in velhas:
        with open(os.path.join(p, "game.wasm"), "rb") as f:
            if hashlib.sha256(f.read()).hexdigest()[:12] != em_uso:
                shutil.rmtree(p)
    guardados = os.path.join(PUBLICO, "arquivos")
    for nome in os.listdir(guardados):
        unico = os.path.join(guardados, nome)
        if os.stat(unico).st_nlink == 1:
            os.unlink(unico)


def atualizar():
    if shutil.disk_usage(BASE).free < LIVRE:
        raise Falha("disco quase cheio, o espelho parou para nao atrapalhar o servidor")
    trava = open(os.path.join(BASE, "trava-atualizar"), "w")    # solta quando o processo acaba
    fcntl.flock(trava, fcntl.LOCK_EX)
    buscar(0)
    depois = linha("rev-parse", "refs/heads/main")
    marca = os.path.join(BASE, "atualizado")
    antes = open(marca).read().strip() if os.path.exists(marca) else ""
    n = 0
    if antes != depois:
        n = publicar(antes)
        itens = git("ls-tree", "-r", "-z", "main", "--", *ADIANTAR).split(b"\0")
        trazer([i.split(b"\t", 1)[0].split()[2].decode() for i in itens if i])
        with open(marca, "w") as f:
            f.write(depois)
    if os.path.isdir(PUBLICO):
        limpar_programa()
    limite = time.time() - GUARDAR
    if os.path.isdir(ARQUIVOS):
        for nome in os.listdir(ARQUIVOS):
            pasta = os.path.join(ARQUIVOS, nome)
            if os.path.getmtime(pasta) < limite:
                shutil.rmtree(pasta, ignore_errors=True)
    if antes != depois:
        print("main em %s, %d versoes do programa publicadas" % (depois[:8], n))


def abrir_chaves(url):
    """{a,b} do curl: um endereco para cada opcao."""
    partes = re.split(r"\{([^{}]*)\}", url)
    opcoes = [[p] if i % 2 == 0 else p.split(",") for i, p in enumerate(partes)]
    return ["".join(c) for c in itertools.product(*opcoes)]


def achar(url):
    """(objeto, nome) do arquivo que o endereco aponta."""
    m = RELEASE.match(url)
    if m:
        ramo = RELEASES.get(m.group(1))
        if not ramo:
            raise Falha("release fora do espelho: " + m.group(1))
        ref, caminho = "refs/heads/" + ramo, urllib.parse.unquote(m.group(2))
    else:
        m = RAW.match(url)
        if not m:
            raise Falha("endereco fora do espelho")
        resto = urllib.parse.unquote(re.split(r"[?#]", m.group(1))[0])
        if resto.startswith("refs/heads/"):
            resto = resto[len("refs/heads/"):]
        primeiro, _, caminho = resto.partition("/")
        ref = "refs/heads/" + primeiro
        if re.fullmatch(r"[0-9a-f]{40}", primeiro):
            ref = primeiro
        elif primeiro != "main":
            # nomes de ramo tem barra (claude/...): vale o ramo mais longo que casa
            ramos = linha("for-each-ref", "--format=%(refname:strip=2)", "refs/heads").splitlines()
            casam = [r for r in ramos if resto.startswith(r + "/")]
            if casam:
                ramo = max(casam, key=len)
                ref, caminho = "refs/heads/" + ramo, resto[len(ramo) + 1:]
    try:
        return linha("rev-parse", "--verify", "-q", "%s:%s" % (ref, caminho)), os.path.basename(caminho)
    except Falha:
        raise Falha("nao existe no repositorio: " + caminho)


def local(url):
    objeto, nome = achar(url)
    destino = os.path.join(ARQUIVOS, objeto, nome)
    if os.path.exists(destino):
        os.utime(os.path.dirname(destino))
    else:
        escrever(objeto, destino)
    return "file://" + urllib.parse.quote(destino)


def curl(args):
    """Troca os enderecos do repositorio por arquivos do espelho e deixa o curl de verdade fazer o resto."""
    try:
        buscar(VALIDADE)
        novos = []
        for a in args:
            if RAW.match(a) or RELEASE.match(a):
                novos += [local(u) for u in abrir_chaves(a)]
            else:
                novos.append(a)
    except (Falha, OSError) as erro:
        # com o repositorio publico o endereco original ainda responde
        print("espelho: %s; tentando o GitHub direto" % erro, file=sys.stderr)
        novos = args
    os.execv(CURL, [CURL, *novos])


def chave():
    if not os.path.exists(CHAVE):
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-C", "vps-espelho", "-f", CHAVE], check=True)
    print(open(CHAVE + ".pub").read().strip())


def origem(nova):
    antiga = linha("remote", "get-url", "origin")
    git("remote", "set-url", "origin", nova)
    try:
        ramos = linha("ls-remote", "origin", "refs/heads/main")
        if not ramos:
            raise Falha("o endereco novo nao tem o ramo main")
        buscar(0)
    except Falha as erro:
        git("remote", "set-url", "origin", antiga)
        sys.exit("NAO TROQUEI, continua em %s\n%s" % (antiga, erro))
    print("Espelho agora busca em " + nova)


def estado():
    main = linha("rev-parse", "refs/heads/main")
    marca = os.path.join(BASE, "ultima-busca")
    versoes = [n for n in os.listdir(PUBLICO) if re.fullmatch(r"[0-9a-f]{40}", n)] if os.path.isdir(PUBLICO) else []
    print(json.dumps({
        "origem": linha("remote", "get-url", "origin"),
        "main": main,
        "ultima_busca_ha_segundos": int(time.time() - os.path.getmtime(marca)),
        "programa_da_main_publicado": main in versoes,
        "versoes_publicadas": len(versoes),
    }, indent=1))


def preparar():
    os.makedirs(BASE, exist_ok=True)
    os.chmod(BASE, 0o700)
    with open(os.path.join(BASE, "github"), "w") as f:
        f.write("github.com %s\n[ssh.github.com]:443 %s\n" % (CHAVE_DO_GITHUB, CHAVE_DO_GITHUB))
    if not os.path.isdir(REPO):
        subprocess.run(["git", "init", "-q", "--bare", REPO], check=True)
        git("remote", "add", "origin", os.environ.get("ESPELHO_ORIGEM", ORIGEM_PUBLICA))
        git("config", "remote.origin.promisor", "true")
        git("config", "remote.origin.partialclonefilter", "blob:none")


def main():
    acao, resto = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if acao == "curl":
        curl(resto)
    acoes = {"preparar": preparar, "atualizar": atualizar, "chave": chave, "origem": origem, "estado": estado}
    if acao not in acoes:
        sys.exit(__doc__)
    try:
        acoes[acao](*resto)
    except Falha as erro:
        sys.exit("ERRO: %s" % erro)


if __name__ == "__main__":
    main()
