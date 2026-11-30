"""Captures des tutoriels : rejoue les scénarios outils/tutos/*.json dans Pixane Video, en français et en anglais.
Usage : python outils/tutos/captures.py [01 02 …] [fr|en]     (voir LISEZMOI.md)
Vidéos (Pexels) et musique (Pixabay), hors du dépôt : dossier PIXANE_TUTO_SOURCES ou « video test/video pour tuto »."""
import json
import os
import shutil
import subprocess
import sys
import winreg
from pathlib import Path

ICI = Path(__file__).resolve().parent
RACINE = ICI.parents[1]
SOURCES = Path(os.environ.get("PIXANE_TUTO_SOURCES", RACINE / "video test" / "video pour tuto"))
TRAVAIL = Path(os.environ.get("PIXANE_TUTO_TRAVAIL", r"D:\dev-pixane\essais\tutos"))
REGLAGES = "Pixane Video Tutos"
CLE = rf"Software\Pixane\{REGLAGES}"

# nom dans les scénarios -> (fichier d'origine, nom montré en français, nom montré en anglais)
VIDEOS = {
    "cote.mp4": ("drone coast-Serg Alesenko.mp4", "Côte.mp4", "Coast.mp4"),
    "ville.mp4": ("ville de nuit-Corentin Jacquemaire.mp4", "Ville de nuit.mp4", "City at night.mp4"),
    "bateau.mp4": ("bateau-Los Muertos Crew.mp4", "Bateau.mp4", "Boat.mp4"),
    "voilier.mp4": ("bateau2-Efrem Efre.mp4", "Voilier.mp4", "Sailboat.mp4"),
    "musique.mp3": ("lo-fi-music-BLESKSOUND-640993-Pixabay.mp3", "Musique lo-fi.mp3", "Lo-fi music.mp3"),
    "chanson.mp3": (("vjgalaxy-french-indie-electropop-03-la-betise-humaine-481042.mp3",
                     "phillbuck-meet-you-again-219500.mp3"), "Chanson.mp3", "Song.mp3"),  # une par langue
    "voix.mp3": (("freesound_community-french-canadian-woman-giving-instructions-01-27768.mp3",
                  "freesound_community-shortfilm-voice-56795.mp3"), "Voix.mp3", "Voice.mp3"),  # une par langue
    "marcheur.mp4": ("Homem de dos2-Pavel Danilyuk.mp4", "Marcheur.mp4", "Hiker.mp4"),
}

RECENTS = {"02": {"fr": ["Mes vacances", "Anniversaire", "Tutoriel cuisine"],
                  "en": ["My holidays", "Birthday", "Cooking tutorial"]}}


def effacer_reglages():
    def vider(cle):
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, cle, 0, winreg.KEY_ALL_ACCESS) as k:
                while True:
                    try:
                        vider(cle + "\\" + winreg.EnumKey(k, 0))
                    except OSError:
                        break
            winreg.DeleteKey(winreg.HKEY_CURRENT_USER, cle)
        except FileNotFoundError:
            pass
    vider(CLE)


def regler(langue):
    valeurs = {
        ("", "langue"): langue,
        ("affichage", "theme"): "sombre",
        ("proxys", "mode"): "jamais",
        ("projets", "sauvegarde_minutes"): 0,
        # dossiers à part : ne jamais lire ni écrire ceux de la vraie installation
        ("dossiers", "projets"): (TRAVAIL / "projets").as_posix(),
        ("dossiers", "travail"): (TRAVAIL / "travail").as_posix(),
        ("dossiers", "exportations"): (TRAVAIL / "exports").as_posix(),
        ("dossiers", "sauvegardes"): (TRAVAIL / "sauvegardes").as_posix(),
    }
    for (groupe, nom), v in valeurs.items():
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, CLE + ("\\" + groupe if groupe else "")) as k:
            winreg.SetValueEx(k, nom, 0, winreg.REG_DWORD if isinstance(v, int) else winreg.REG_SZ, v)


def jouer(scenario: Path, langue: str) -> bool:
    videos = TRAVAIL / "videos" / langue
    videos.mkdir(parents=True, exist_ok=True)
    texte = scenario.read_text(encoding="utf-8")
    for cle, (origine, fr, en) in VIDEOS.items():
        nom = fr if langue == "fr" else en
        if isinstance(origine, tuple):
            origine = origine[0 if langue == "fr" else 1]
        if cle in texte and not (videos / nom).exists():
            shutil.copyfile(SOURCES / origine, videos / nom)
        texte = texte.replace(f'"{cle}"', json.dumps(nom, ensure_ascii=False))
        texte = texte.replace(f"ligne:{cle[:-4]}\"", f"ligne:{nom[:-4]}\"")
    texte = texte.replace("@EXPORTS@", (TRAVAIL / "exports").as_posix())
    for d in ("projets", "travail", "exports", "sauvegardes"):
        (TRAVAIL / d).mkdir(parents=True, exist_ok=True)
    for f in (TRAVAIL / "exports").iterdir():  # dossier d'essai à nous : exports de la fois précédente
        if f.is_file():
            f.unlink()
    joue = TRAVAIL / f"{scenario.stem}-{langue}.json"
    joue.write_text(texte, encoding="utf-8")
    sortie = RACINE / "docs" / "tutoriels" / langue / "images"
    effacer_reglages()
    regler(langue)
    if scenario.stem in RECENTS:  # menu Projets récents : noms d'exemple (aucun fichier ouvert)
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, CLE + "\projets") as k:
            noms = [TRAVAIL / "projets" / f"{n}.pixvid" for n in RECENTS[scenario.stem][langue]]
            for f in noms:  # vides : seulement pour que les lignes du menu soient actives
                f.touch()
            winreg.SetValueEx(k, "recents", 0, winreg.REG_MULTI_SZ, [f.as_posix() for f in noms])
    env = dict(os.environ, PIXANE_REGLAGES=REGLAGES, PIXANE_TUTO=str(joue), PIXANE_TUTO_SORTIE=str(sortie),
               PIXANE_TUTO_VIDEOS=str(videos), QT_SCALE_FACTOR="1")
    try:
        r = subprocess.run([str(RACINE / "build" / "Pixane Video.exe")], env=env, cwd=RACINE / "build", timeout=300,
                           capture_output=True, encoding="utf-8", errors="replace")
        print(f"--- {scenario.stem} {langue} : code {r.returncode}\n{r.stdout}{r.stderr[-3000:]}")
        return r.returncode == 0
    except subprocess.TimeoutExpired as e:
        print(f"--- {scenario.stem} {langue} : trop long\n{e.stdout}\n{e.stderr}")
        return False
    finally:
        effacer_reglages()


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    args = sys.argv[1:]
    langues = [a for a in args if a in ("fr", "en")] or ["fr", "en"]
    numeros = [a for a in args if a not in ("fr", "en")]
    scenarios = [s for s in sorted(ICI.glob("*.json")) if not numeros or s.stem in numeros]
    if not scenarios:
        print("aucun scénario")
        return 1
    return 0 if all([jouer(s, l) for s in scenarios for l in langues]) else 1


if __name__ == "__main__":
    sys.exit(main())
