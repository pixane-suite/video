"""Planche de contrôle : toutes les captures d'un tutoriel, français à gauche, anglais à droite.
Usage : python outils/tutos/planche.py 02 sortie.png"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw

racine = Path(__file__).resolve().parents[2] / "docs" / "tutoriels"
num, sortie = sys.argv[1], sys.argv[2]
noms = sorted((p.name for p in (racine / "fr" / "images").glob(f"{num}-*.webp")), key=lambda n: int(n[3:-5]))
lignes = []
for n in noms:
    paire = [Image.open(racine / l / "images" / n).convert("RGB") for l in ("fr", "en")]
    for i in paire:
        i.thumbnail((700, 460))
    lignes.append((n, paire))
planche = Image.new("RGB", (1420, sum(max(a.height, b.height) + 26 for _, (a, b) in lignes)), (255, 255, 255))
d, y = ImageDraw.Draw(planche), 0
for n, (a, b) in lignes:
    d.text((4, y + 6), n, fill=(0, 0, 0))
    planche.paste(a, (0, y + 24))
    planche.paste(b, (720, y + 24))
    y += max(a.height, b.height) + 26
planche.save(sortie)
