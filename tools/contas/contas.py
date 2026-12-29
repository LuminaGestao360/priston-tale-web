#!/usr/bin/env python3
"""Pergunta ao site se um ID novo e de alguem (contas.md, SrcServer/Contas.cpp).

O server.exe escreve o pedido em DataServer/contas/pede e espera a resposta em DataServer/contas/diz.
Aqui so passa um resumo (SHA-256) da senha, nunca a senha. O arquivo "vivo" diz ao servidor que o site
esta respondendo; sem ele, o servidor volta sozinho a aceitar como antes, e ninguem fica de fora.

Tambem leva e traz os convites de amigos (convite.md, SrcServer/Convite.cpp), numa linha a parte para nunca atrasar um
login: contas/convites.txt recebe do site quem convidou quem, e contas/nivel30/<id>.txt diz ao site quem ja vale.
"""
import glob
import json
import os
import re
import sys
import threading
import time
import urllib.request

BASE = sys.argv[1] if len(sys.argv) > 1 else "/opt/priston"
SITE = os.environ.get("CONTAS_SITE", "https://eternalpriston.lovable.app/api/public/conta-conferir")
INVITES = SITE.replace("conta-conferir", "convites")
PING = 60  # segundos entre um "esta ai?" e outro
ID = re.compile(r"[a-z][a-z0-9]{3,15}")  # a regra de ID do site (game-id.ts)
PROOF = re.compile(r"[0-9a-f]{64}")
ANSWERS = ("site", "senha", "livre")
PAIR = re.compile(r"[a-z][a-z0-9]{3,15} [a-z][a-z0-9]{3,15}")


class Seguir(urllib.request.HTTPRedirectHandler):
    """O site muda de endereco com um 307, e o Python nao repete um POST sozinho: aqui repete, so em https."""

    def redirect_request(self, request, answer, code, message, headers, url):
        if code in (307, 308) and request.data is not None and url.startswith("https://"):
            return urllib.request.Request(url, data=request.data, headers=request.headers, method="POST")
        return super().redirect_request(request, answer, code, message, headers, url)


SITE_OPENER = urllib.request.build_opener(Seguir)


def ask(key, **more):
    """A resposta do site, ou None quando ele nao responde."""
    body = json.dumps(dict(more, token=key)).encode()
    request = urllib.request.Request(
        SITE, data=body, headers={"content-type": "application/json", "user-agent": "priston-contas"}
    )
    try:
        with SITE_OPENER.open(request, timeout=5) as answer:
            return answer.read(20).decode("ascii", "replace").strip()
    except (OSError, ValueError):
        return None


def write(path, text, owner):
    """Troca o arquivo de uma vez, com o dono do DataServer (o jogo pode nao rodar como root)."""
    with open(path + ".new", "w", encoding="ascii") as handle:
        handle.write(text)
    os.chown(path + ".new", owner.st_uid, owner.st_gid)
    os.replace(path + ".new", path)


def clean(folder):
    """Pedidos e respostas que ninguem buscou."""
    for path in glob.glob(os.path.join(folder, "*")):
        try:
            if time.time() - os.path.getmtime(path) > 60:
                os.remove(path)
        except OSError:
            pass


def invites(home, key, owner):
    """Uma ida ao site: entrega quem chegou ao nivel e traz os convites que ainda nao valem."""
    done = os.path.join(home, "nivel30")
    ready = [n[:-4] for n in sorted(os.listdir(done)) if n.endswith(".txt") and ID.fullmatch(n[:-4])][:100]
    body = json.dumps({"token": key, "prontos": ready}).encode()
    request = urllib.request.Request(
        INVITES, data=body, headers={"content-type": "application/json", "user-agent": "priston-contas"}
    )
    with SITE_OPENER.open(request, timeout=20) as answer:
        lines = answer.read(1000000).decode("ascii", "replace").splitlines()
    # a primeira e a ultima linha provam que a resposta e do site e veio inteira
    if len(lines) < 2 or lines[0] != "convites" or lines[-1] != "fim":
        raise ValueError("resposta estranha")
    pairs = [line for line in lines[1:-1] if PAIR.fullmatch(line)]
    write(os.path.join(home, "convites.txt"), "".join(pair + "\n" for pair in pairs), owner)
    for name in ready:
        os.remove(os.path.join(done, name + ".txt"))
    return len(pairs)


def follow_invites(home, key, owner):
    state = None
    while True:
        try:
            said = "%d esperando" % invites(home, key, owner)
        except (OSError, ValueError):
            said = "o site nao respondeu, tento de novo"
        if said != state:
            print("convites: " + said, flush=True)
            state = said
        time.sleep(PING)


def main():
    server = glob.glob(os.path.join(BASE, "[Dd]ata[Ss]erver"))
    if not server:
        sys.exit("contas: nao achei o DataServer em " + BASE)
    with open(os.path.join(BASE, "painel", "chave"), encoding="ascii") as handle:
        key = handle.read().strip()
    owner = os.stat(server[0])
    home = os.path.join(server[0], "contas")
    asks, says = os.path.join(home, "pede"), os.path.join(home, "diz")
    for folder in (home, asks, says, os.path.join(home, "nivel30")):
        os.makedirs(folder, exist_ok=True)
        os.chown(folder, owner.st_uid, owner.st_gid)

    threading.Thread(target=follow_invites, args=(home, key, owner), daemon=True).start()
    checked, state = None, None
    while True:
        for name in sorted(os.listdir(asks)):
            if not name.endswith(".txt"):
                continue
            path = os.path.join(asks, name)
            try:
                with open(path, encoding="latin-1") as handle:
                    words = handle.read(200).split()
                os.remove(path)
            except OSError:
                continue
            if len(words) != 2 or not PROOF.fullmatch(words[1]):
                continue
            # um ID que o site nao aceita nunca e de uma conta de la
            said = ask(key, id=words[0], proof=words[1]) if ID.fullmatch(words[0]) else "livre"
            if said in ANSWERS:
                write(os.path.join(says, name), said + "\n", owner)
            print("contas: %s -> %s" % (ascii(words[0]), said if said in ANSWERS else "sem resposta"), flush=True)
        if checked is None or time.monotonic() - checked >= PING:
            checked = time.monotonic()
            up = ask(key) == "vivo"
            if up:
                write(os.path.join(home, "vivo"), "%d\n" % time.time(), owner)
            if up != state:
                print("contas: o site %s" % ("responde" if up else "nao responde, o jogo aceita como antes"), flush=True)
                state = up
            clean(asks)
            clean(says)
        time.sleep(0.2)


if __name__ == "__main__":
    main()
