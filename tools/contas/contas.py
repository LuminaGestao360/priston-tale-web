#!/usr/bin/env python3
"""Pergunta ao site se um ID novo e de alguem (contas.md, SrcServer/Contas.cpp).

O server.exe escreve o pedido em DataServer/contas/pede e espera a resposta em DataServer/contas/diz.
Aqui so passa um resumo (SHA-256) da senha, nunca a senha. O arquivo "vivo" diz ao servidor que o site
esta respondendo; sem ele, o servidor volta sozinho a aceitar como antes, e ninguem fica de fora.
"""
import glob
import json
import os
import re
import sys
import time
import urllib.request

BASE = sys.argv[1] if len(sys.argv) > 1 else "/opt/priston"
SITE = os.environ.get("CONTAS_SITE", "https://eternalpriston.lovable.app/api/public/conta-conferir")
PING = 60  # segundos entre um "esta ai?" e outro
ID = re.compile(r"[a-z][a-z0-9]{3,15}")  # a regra de ID do site (game-id.ts)
PROOF = re.compile(r"[0-9a-f]{64}")
ANSWERS = ("site", "senha", "livre")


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


def main():
    server = glob.glob(os.path.join(BASE, "[Dd]ata[Ss]erver"))
    if not server:
        sys.exit("contas: nao achei o DataServer em " + BASE)
    with open(os.path.join(BASE, "painel", "chave"), encoding="ascii") as handle:
        key = handle.read().strip()
    owner = os.stat(server[0])
    home = os.path.join(server[0], "contas")
    asks, says = os.path.join(home, "pede"), os.path.join(home, "diz")
    for folder in (home, asks, says):
        os.makedirs(folder, exist_ok=True)
        os.chown(folder, owner.st_uid, owner.st_gid)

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
