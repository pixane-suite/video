"""Recopie le guide (docs/guide.fr.md, docs/guide.en.md) dans README.md et README.en.md, entre <!-- guide --> et
<!-- /guide -->, comme pour Pixane Photo. Le titre du guide (première ligne « # … ») n'est pas recopié."""
from pathlib import Path

RACINE = Path(__file__).resolve().parent.parent

for readme, guide in (("README.md", "docs/guide.fr.md"), ("README.en.md", "docs/guide.en.md")):
    texte = (RACINE / guide).read_text(encoding="utf-8").replace("\r\n", "\n")
    lignes = texte.split("\n")
    if lignes and lignes[0].startswith("# "):
        lignes = lignes[1:]
    # « Pour qui ? » est déjà en haut du README
    lignes = [x for x in lignes if not x.startswith(("**Pour qui ?**", "**Who is it for?**"))]
    corps = "\n".join(lignes).strip("\n")
    chemin = RACINE / readme
    r = chemin.read_text(encoding="utf-8")
    debut, fin = "<!-- guide -->", "<!-- /guide -->"
    i, j = r.index(debut) + len(debut), r.index(fin)
    r = r[:i] + "\n" + corps + "\n" + r[j:]
    chemin.write_text(r, encoding="utf-8", newline="\n")
    print(readme, ":", len(corps.splitlines()), "lignes du guide")
