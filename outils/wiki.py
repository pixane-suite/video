"""Fabrique les pages du wiki GitHub de Pixane Video à partir des fichiers du dépôt (rien n'est écrit deux fois) :
guide (docs/guide.*.md), tutoriels (docs/tutoriels) et questions fréquentes (docs/questions.*.md).
Usage : python outils/wiki.py <dossier du wiki> [dossier de l'aperçu HTML]   (l'aperçu demande PySide6)
Rien n'est envoyé : publier = « git push » dans le dossier du wiki."""
import re
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parent.parent
DEPOT = "https://github.com/pixane-suite/video"
IMAGES = "https://raw.githubusercontent.com/pixane-suite/video/main/docs/tutoriels"
LOGO = "https://raw.githubusercontent.com/pixane-suite/video/main/ressources/pixane-video-256.png"


def logo(taille: int, lien: str) -> str:
    return f'<p align="center"><a href="{lien}"><img src="{LOGO}" alt="Pixane Video" width="{taille}"></a></p>\n\n'


# pages du guide : (nom fr, titre fr, nom en, titre en, rang des chapitres du guide)
PAGES = [
    ("Fenetre-et-projets", "Fenêtre et projets", "Window-and-projects", "Window and projects", [0, 1]),
    ("Importer-et-capturer", "Importer et capturer", "Import-and-record", "Import and record", [3, 20]),
    ("Monter", "Monter", "Editing", "Editing", [4, 5, 6, 7, 8, 9, 10, 15]),
    ("Son", "Son", "Sound", "Sound", [11, 19, 21, 31]),
    ("Fondus-transitions-vitesse", "Fondus, transitions, vitesse", "Fades-transitions-speed", "Fades, transitions, speed",
     [33, 34, 12]),
    ("Effets-et-couleurs", "Effets et couleurs", "Effects-and-colours", "Effects and colours", [13, 14, 35, 17, 18, 22, 30]),
    ("Titres-et-sous-titres", "Titres et sous-titres", "Titles-and-subtitles", "Titles and subtitles", [29, 32]),
    ("Intelligence-artificielle", "Intelligence artificielle", "Artificial-intelligence", "Artificial intelligence",
     [23, 24, 25, 26, 27]),
    ("Piloter-par-un-assistant", "Piloter par un assistant IA", "Driven-by-an-assistant", "Driven by an AI assistant", [28]),
    ("Apercu-fluide", "Aperçu fluide", "Smooth-preview", "Smooth preview", [16, 36]),
    ("Exporter", "Exporter et échanger", "Exporting", "Exporting and exchanging", [39, 37, 38]),
    ("Preferences-et-aide", "Préférences, apparence, aide", "Preferences-and-help", "Preferences, appearance, help",
     [2, 40, 41, 42, 43, 44]),
    ("Raccourcis", "Raccourcis clavier", "Shortcuts", "Keyboard shortcuts", [45]),
]
T = {
    "fr": dict(accueil="Accueil", guide="Guide", tutos="Tutoriels", faq="Questions-frequentes", titre_faq="Questions fréquentes",
               prec="Précédent", suiv="Suivant", sommaire="Dans cette page", telecharger="Télécharger",
               intro="Bienvenue dans l'aide de **Pixane Video**, logiciel de montage vidéo gratuit pour Windows.",
               debut="Première fois ? Commencez par le tutoriel **[{}]({})**.",
               note="Les mêmes textes sont dans le logiciel : **Aide > Guide de Pixane Video** et **Aide > Tutoriels** (F1), avec une recherche.",
               liste="Pas à pas, avec des images. Durée : 5 à 10 minutes chacun."),
    "en": dict(accueil="Home-English", guide="Guide", tutos="Tutorials", faq="Frequently-asked-questions",
               titre_faq="Frequently asked questions", prec="Previous", suiv="Next", sommaire="On this page", telecharger="Download",
               intro="Welcome to the help of **Pixane Video**, free video editing software for Windows.",
               debut="First time? Start with the tutorial **[{}]({})**.",
               note="The same texts are in the program: **Help > Pixane Video guide** and **Help > Tutorials** (F1), with a search.",
               liste="Step by step, with pictures. 5 to 10 minutes each."),
}


def lire(chemin: Path) -> str:
    return chemin.read_text(encoding="utf-8").replace("\r\n", "\n")


def ancre(titre: str) -> str:
    """Ancre donnée par GitHub à un titre."""
    t = re.sub(r"[*`]", "", titre).strip().lower()
    return re.sub(r"[^\w\- ]", "", t).replace(" ", "-")


def titres(texte: str):
    code = False
    for ligne in texte.split("\n"):
        if ligne.startswith("```"):
            code = not code
        m = None if code else re.match(r"(#{1,4}) (.+)", ligne)
        if m:
            yield len(m[1]), m[2]


def chapitres(langue: str) -> list[str]:
    morceaux = re.split(r"(?m)^(?=## )", lire(RACINE / f"docs/guide.{langue}.md"))[1:]
    attendus = sorted(i for p in PAGES for i in p[4])
    if attendus != list(range(len(morceaux))):
        sys.exit(f"guide.{langue}.md : {len(morceaux)} chapitres, PAGES en range {len(attendus)} : compléter PAGES")
    return [m.rstrip() + "\n" for m in morceaux]


def fabriquer() -> dict[str, str]:
    pages: dict[str, str] = {}
    menu = []
    for langue, k in (("fr", 0), ("en", 2)):
        t = T[langue]
        ch = chapitres(langue)
        version = re.search(r"(?m)^\*Version .+$", lire(RACINE / f"docs/guide.{langue}.md"))[0]
        pour_qui = re.search(r"(?m)^\*\*(?:Pour qui|Who is it for).+$", lire(RACINE / f"docs/guide.{langue}.md"))[0]
        ou = {}                                                    # ancre du guide -> page
        corps = {}
        for p in PAGES:
            corps[p[k]] = "\n".join(ch[i] for i in p[4])
            for _n, titre in titres(corps[p[k]]):
                ou.setdefault(ancre(titre), p[k])
        faq = lire(RACINE / f"docs/questions.{langue}.md")
        for _n, titre in titres(faq):
            ou.setdefault(ancre(titre), t["faq"])

        def relier(texte: str, page: str) -> str:
            def f(m):
                if m[1] not in ou:
                    sys.exit(f"{page} : lien vers une partie inconnue (#{m[1]})")
                return f"](#{m[1]})" if ou[m[1]] == page else f"]({ou[m[1]]}#{m[1]})"
            texte = re.sub(r"\]\(#([^)]+)\)", f, texte)
            return re.sub(r"\]\(\.\./\.\./(\w)", rf"]({DEPOT}/\1", texte)   # ../../issues/new…

        for p in PAGES:
            som = "\n".join(f"- [{x}](#{ancre(x)})" for n, x in titres(corps[p[k]]) if n == 2)
            tete = f"**{t['sommaire']}**\n\n{som}\n\n---\n\n" if len(p[4]) > 1 else ""
            pages[p[k]] = tete + relier(corps[p[k]], p[k])
        pages[t["faq"]] = relier(faq, t["faq"])

        # tutoriels
        dossier = RACINE / "docs/tutoriels" / langue
        liste = []
        for f in sorted(dossier.glob("*.md")):
            texte = lire(f)
            liste.append(((("Tutoriel-" if langue == "fr" else "Tutorial-") + f.stem), texte.split("\n", 1)[0][2:].strip(), texte))
        for i, (nom, _titre, texte) in enumerate(liste):
            texte = texte.split("\n", 1)[1].lstrip("\n")           # GitHub montre déjà le nom de la page
            texte = f"# {liste[i][1]}\n\n" + re.sub(r"\]\(images/", f"]({IMAGES}/{langue}/images/", texte).rstrip()
            texte = re.sub(r"\]\((\d\d-[\w-]+)\.md", rf"]({nom.split('-')[0]}-\1", texte)
            liens = []
            if i:
                liens.append(f"← {t['prec']} : [{liste[i - 1][1]}]({liste[i - 1][0]})")
            liens.append(f"[{t['tutos']}]({t['tutos']})")
            if i + 1 < len(liste):
                liens.append(f"{t['suiv']} : [{liste[i + 1][1]}]({liste[i + 1][0]}) →")
            pages[nom] = texte + "\n\n---\n\n" + " · ".join(liens) + "\n"
        pages[t["tutos"]] = t["liste"] + "\n\n" + "\n".join(f"- [{x}]({nom})" for nom, x, _t in liste) + "\n"

        # accueil et menu
        guide = "\n".join(f"- [{p[k + 1]}]({p[k]})" for p in PAGES)
        autre = "[English version](Home-English)" if langue == "fr" else "[Version française](Home)"
        pages["Home" if langue == "fr" else t["accueil"]] = (
            logo(128, DEPOT) + f"{t['intro']} {autre}\n\n{version}\n\n{pour_qui}\n\n{t['debut'].format(liste[0][1], liste[0][0])}\n\n## {t['guide']}\n\n{guide}\n\n"
            f"## {t['tutos']}\n\n[{t['tutos']} ({len(liste)})]({t['tutos']})\n\n## {t['titre_faq']}\n\n[{t['titre_faq']}]({t['faq']})\n\n"
            f"---\n\n{t['note']}\n\n[{t['telecharger']}]({DEPOT}/releases) · [GitHub]({DEPOT})\n")
        menu.append((langue, f"**[{'Français' if langue == 'fr' else 'English'}]({'Home' if langue == 'fr' else t['accueil']})**\n\n"
                     f"- [{t['tutos']}]({t['tutos']})\n- [{t['titre_faq']}]({t['faq']})\n\n<details{' open' if langue == 'fr' else ''}>"
                     f"<summary>{t['guide']}</summary>\n\n{guide}\n\n</details>\n"))
    pages["_Sidebar"] = logo(72, DEPOT + "/wiki") + "\n---\n\n".join(m for _l, m in menu)
    pages["_Footer"] = f"[Pixane Video]({DEPOT}) · Suite Pixane · © 2026 Georges Christophe (chrypox)\n"
    return pages


def verifier(pages: dict[str, str]) -> list[str]:
    """Chaque lien interne mène à une page et à une partie qui existent ; chaque image existe dans le dépôt."""
    fautes = [] if (RACINE / "ressources" / LOGO.rsplit("/", 1)[1]).is_file() else ["logo absent"]
    ancres = {n: {ancre(x) for _k, x in titres(t)} for n, t in pages.items()}
    for nom, texte in pages.items():
        for lien in re.findall(r"\]\(([^)\s]+)\)", texte):
            if lien.startswith(IMAGES):
                if not (RACINE / "docs/tutoriels" / lien[len(IMAGES) + 1:]).is_file():
                    fautes.append(f"{nom} : image absente {lien}")
            elif not lien.startswith(("http", "mailto")):
                page, _d, a = lien.partition("#")
                if (page or nom) not in pages or (a and a not in ancres[page or nom]):
                    fautes.append(f"{nom} : lien cassé {lien}")
    return fautes


def apercu(pages: dict[str, str], dossier: Path) -> None:
    """Pages HTML à ouvrir sur le PC, proches de l'allure de GitHub."""
    from PySide6.QtGui import QGuiApplication, QTextDocument
    app = QGuiApplication.instance() or QGuiApplication([])        # noqa: F841 (gardée en vie)
    dossier.mkdir(parents=True, exist_ok=True)

    def html(texte: str) -> str:
        # le logo (HTML) est mis à part : Qt perd le texte qui suit un bloc HTML
        m = re.match(r'<p align="center">.*?</p>\n', texte)
        haut, texte = (m[0], texte[m.end():]) if m else ("", texte)
        d = QTextDocument()
        d.setMarkdown(re.sub(r"</?(details|summary)[^>]*>", "", texte), QTextDocument.MarkdownDialectGitHub)
        h = re.search(r"<body[^>]*>(.*)</body>", d.toHtml(), re.S)[1]
        h = re.sub(r' style="[^"]*"', "", h).replace(IMAGES, (RACINE / "docs/tutoriels").as_uri())
        haut = haut.replace(LOGO, (RACINE / "ressources/pixane-video-256.png").as_uri())
        h = re.sub(r"<(h[1-4])>(.*?)</\1>", lambda m: f'<{m[1]} id="{ancre(re.sub("<[^>]+>", "", m[2]))}">{m[2]}</{m[1]}>', h, flags=re.S)
        return haut + re.sub(r'href="(?!http|file|mailto|#)([^"#]+)', r'href="\1.html', h)

    style = ("body{font:16px/1.55 'Segoe UI',sans-serif;margin:0;color:#1f2328}main{max-width:900px;padding:24px 32px}"
             "nav{width:270px;padding:24px;border-left:1px solid #d1d9e0;font-size:14px}.p{display:flex;max-width:1280px;margin:auto}"
             "img{max-width:100%}table{border-collapse:collapse}td,th{border:1px solid #d1d9e0;padding:6px 12px}a{color:#0969da}"
             "h1,h2{border-bottom:1px solid #d1d9e0;padding-bottom:6px}code{background:#eff1f3;padding:2px 5px}")
    cote = html(pages["_Sidebar"])
    for nom, texte in pages.items():
        if not nom.startswith("_"):
            titre = "" if re.search(r"(?m)^# ", texte) else f"<h1>{nom.replace('-', ' ')}</h1>"
            (dossier / f"{nom}.html").write_text(
                f"<!doctype html><meta charset=utf-8><title>{nom.replace('-', ' ')}</title><style>{style}</style><div class=p><main>{titre}"
                f"{html(texte)}</main><nav>{cote}</nav></div>", encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sortie = Path(sys.argv[1])
    sortie.mkdir(parents=True, exist_ok=True)
    pages = fabriquer()
    fautes = verifier(pages)
    print("\n".join(fautes) or "liens et images : tous bons")
    for ancien in sortie.glob("*.md"):
        if ancien.stem not in pages:
            print("page qui n'est pas fabriquée ici (laissée) :", ancien.name)
    for nom, texte in pages.items():
        (sortie / f"{nom}.md").write_text(texte, encoding="utf-8", newline="\n")
    print(len(pages), "pages dans", sortie)
    if len(sys.argv) > 2:
        apercu(pages, Path(sys.argv[2]))
    sys.exit(1 if fautes else 0)
