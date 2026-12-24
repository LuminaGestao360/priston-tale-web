#!/usr/bin/env python3
"""Onde os jogadores param: le DataServer/Registro/*.csv (Novidades.cpp, novidades.md) e mostra o resumo na tela.

  python3 relatorio.py [pasta DataServer] [dias]      dias: so quem comecou nos ultimos N dias (0 = todos)

Um personagem "parou" quando nao entra ha 3 dias ou mais.
"""
import collections, datetime, glob, os, re, sys

NIVEIS = (5, 10, 20, 40, 60, 100)
PARADO = 3


def ler(pasta):
    gente = {}
    for arq in sorted(glob.glob(os.path.join(pasta, "Registro", "*.csv"))):
        with open(arq, encoding="cp1252", errors="replace") as f:
            for linha in f:
                c = linha.rstrip("\r\n").split(";")
                if len(c) != 8:
                    continue
                try:
                    dia = datetime.date.fromisoformat(c[0][:10])
                    nivel, minutos = int(c[4]), int(c[5])
                except ValueError:
                    continue
                j = gente.setdefault(c[2].lower(), {"novo": None, "dias": set(), "nivel": 0, "min": 0, "chegou": {}, "mapa": "", "carta": 0})
                if c[6] == "novo" and c[7] == "":
                    j["novo"] = dia
                j["dias"].add(dia)
                j["nivel"], j["min"] = max(j["nivel"], nivel), max(j["min"], minutos)
                for n in NIVEIS:
                    if nivel >= n:
                        j["chegou"].setdefault(n, minutos)
                if c[6] == "novidade" and c[7].isdigit():
                    j["carta"] = int(c[7])
                if c[6] == "saiu" and ">" in c[7]:
                    j["mapa"] = c[7].split(">")[0]
    return gente


def titulos(pasta):
    for nome in (os.path.join(pasta, "..", "Cartas.txt"), "Cartas.txt"):
        if os.path.exists(nome):
            with open(nome, encoding="utf-8", errors="replace") as f:
                return {int(m[1]): m[2].strip() for m in (re.match(r"carta (\d+) \|[^|]*\|[^|]*\|([^|]*)", l) for l in f) if m}
    return {}


def pct(a, b):
    return "%d de %d (%d%%)" % (a, b, round(100 * a / b)) if b else "0"


def resumo(gente, nomes, hoje, dias=0):
    novos = [j for j in gente.values() if j["novo"] and (not dias or (hoje - j["novo"]).days <= dias)]
    out = ["Personagens novos: %d" % len(novos)]
    if not novos:
        return out + ["Ainda nao ha personagem novo no registro."]
    out.append("")
    for n in NIVEIS:
        la = sorted(j["chegou"][n] for j in novos if n in j["chegou"])
        out.append("Chegaram ao nivel %3d: %s%s" % (n, pct(len(la), len(novos)), ", em %d min de jogo (o do meio)" % la[len(la) // 2] if la else ""))
    out.append("")
    um = [j for j in novos if (hoje - j["novo"]).days >= 1]
    out.append("Voltaram no dia seguinte: " + pct(sum(j["novo"] + datetime.timedelta(1) in j["dias"] for j in um), len(um)))
    sete = [j for j in novos if (hoje - j["novo"]).days >= 14]
    out.append("Voltaram na semana seguinte: " + pct(sum(any(7 <= (d - j["novo"]).days < 14 for d in j["dias"]) for j in sete), len(sete)))
    parados = [j for j in novos if (hoje - max(j["dias"])).days >= PARADO]
    out += ["", "Pararam (sem entrar ha %d dias ou mais): %s" % (PARADO, pct(len(parados), len(novos)))]
    for titulo, chave in (
        ("  no nivel", lambda j: "%d a %d" % (j["nivel"] // 5 * 5, j["nivel"] // 5 * 5 + 4)),
        ("  no mapa", lambda j: j["mapa"] or "?"),
        ("  depois da novidade", lambda j: nomes.get(j["carta"], "carta %d" % j["carta"]) if j["carta"] else "nenhuma"),
    ):
        for nome, k in collections.Counter(chave(j) for j in parados).most_common(5):
            out.append("%s %s: %d" % (titulo, nome, k))
    return out


if __name__ == "__main__":
    pasta = sys.argv[1] if len(sys.argv) > 1 else "/opt/priston/DataServer"
    dias = int(sys.argv[2]) if len(sys.argv) > 2 else 0
    hoje = (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(hours=3)).date()
    print("\n".join(resumo(ler(pasta), titulos(pasta), hoje, dias)))
