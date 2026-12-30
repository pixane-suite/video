"""Fabrique le logo de Pixane Video (Suite Pixane, idée C : « P en pixels » violet-bleu et symbole ▶, version
« presque 2 fois plus grand » de la planche suite-C-tailles) : SVG, ICO multi-tailles, PNG 256.
Le même dessin à toutes les tailles, sans agrandissement ni P simplifié, exactement comme la planche.
Reprend les fonctions de Pixane Photo (D:\retouche-ia\outils, lu sans être modifié).
Usage : D:\retouche-ia\.venv\Scripts\python outils\logo_video.py"""
import io
import sys
from pathlib import Path

from PIL import Image
from PySide6.QtCore import QBuffer, QIODevice
from PySide6.QtGui import QGuiApplication

sys.path.insert(0, r"D:\retouche-ia\outils")
from logos_pixane import rendre, svg  # noqa: E402
from logos_suite import logo_final  # noqa: E402

defs, corps = logo_final("Video")
# même taille que Pixane Photo et la Suite dans la barre des tâches : le carré remplit l'image (252 sur 256)
complet = svg(defs, corps).replace('viewBox="0 0 256 256"', 'viewBox="10.16 10.16 235.68 235.68"')
app = QGuiApplication(sys.argv)
dossier = Path(__file__).resolve().parents[1] / "ressources"


def pil(code, t):
    q = rendre(code, t)
    buf = QBuffer()
    buf.open(QIODevice.WriteOnly)
    q.save(buf, "PNG")
    return Image.open(io.BytesIO(bytes(buf.data()))).convert("RGBA")


tailles = [16, 20, 24, 32, 40, 48, 64, 128, 256]
images = [pil(complet, t) for t in tailles]
dossier.mkdir(exist_ok=True)
(dossier / "pixane-video.svg").write_text(complet, encoding="utf-8")
images[-1].save(dossier / "pixane-video.ico", format="ICO", sizes=[(t, t) for t in tailles], append_images=images[:-1])
images[-1].save(dossier / "pixane-video-256.png")
print("ok")
