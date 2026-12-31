"""Grava as conversas das missoes padrao (dialogos.txt) em data/image/Sinimage/Quest/*.sin.

  python3 tools/missoes-basicas/gerar.py

Quebra as linhas para caber na janela do jogo, em cp1252 e CR LF. Depois:
  python3 "[project]/src/web/manifest_add.py" ...   (os arquivos mudados, para o data_manifest.txt)
"""
import os
import textwrap

AQUI = os.path.dirname(os.path.abspath(__file__))
SAIDA = os.path.join(AQUI, "..", "..", "data", "image", "Sinimage", "Quest")
LARGURA = 46


def grava(nome, linhas):
    texto = []
    for i, linha in enumerate(linhas):
        # um titulo entre colchetes gruda no que vem depois; os outros paragrafos ganham uma linha vazia
        if i and not linhas[i - 1].startswith("[") and not linha.startswith("$$") and not linhas[i - 1].startswith("$$"):
            texto.append("")
        texto += textwrap.wrap(linha, LARGURA) if not linha.startswith("$$") else [linha]
    dados = "\r\n".join(texto).encode("cp1252")
    assert len(texto) < 78 and max(map(len, texto)) <= LARGURA, nome
    with open(os.path.join(SAIDA, nome + ".sin"), "wb") as f:
        f.write(dados)
    return len(texto)


def main():
    nome, linhas, feitos = None, [], {}
    with open(os.path.join(AQUI, "dialogos.txt"), encoding="utf-8") as f:
        for linha in list(f) + ["== \n"]:
            linha = linha.rstrip("\n")
            if linha.startswith("#") or not linha:
                continue
            if linha.startswith("== ") or linha == "==":
                if nome:
                    feitos[nome] = grava(nome, linhas)
                nome, linhas = linha[3:].strip(), []
            else:
                linhas.append(linha)
    print(len(feitos), "conversas; a mais longa tem", max(feitos.values()), "linhas")


if __name__ == "__main__":
    main()
