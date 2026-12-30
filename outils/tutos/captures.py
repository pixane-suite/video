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
# plusieurs captures en même temps : un nom de réglages (PIXANE_TUTO_NOM) et un PIXANE_TUTO_TRAVAIL chacune
REGLAGES = "Pixane Video Tutos" + os.environ.get("PIXANE_TUTO_NOM", "")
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

# textes qui ne passent pas par la traduction (noms des modèles de titres, lus dans leurs fichiers) : nom anglais
EN = {"Nom et fonction": "Name and role", "Lieu et date": "Place and date", "Réseaux sociaux": "Social media",
      "Journal télévisé": "TV news", "Bandeaux : styles": "Lower thirds: styles",
      "Agrandir ×2 (IA)…": "Upscale ×2 (AI)…", "Agrandir ×4 (IA)…": "Upscale ×4 (AI)…",
      "Ralenti fluide ×2 (IA)…": "Smooth slow motion ×2 (AI)…"}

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


def video_avec_texte(sortie: Path, langue: str) -> None:
    """Le bateau avec un faux logo de chaîne et un titre incrustés (pour « Enlever un texte »)."""
    from PIL import Image, ImageDraw, ImageFont
    calque = Image.new("RGBA", (1920, 1080), (0, 0, 0, 0))
    d = ImageDraw.Draw(calque)
    police = lambda t: ImageFont.truetype(r"C:\Windows\Fonts\segoeuib.ttf", t)
    d.text((1695, 105), "PIXEL TV", font=police(60), fill="white", anchor="mm", stroke_width=3, stroke_fill="black")
    titre = "Mes vacances en mer" if langue == "fr" else "My holiday at sea"
    d.text((960, 930), titre, font=police(84), fill="white", anchor="mm", stroke_width=3, stroke_fill="black")
    png = sortie.with_suffix(".png")
    calque.save(png)
    mlt = Path(r"D:\dev-pixane\mlt")
    env = dict(os.environ, MLT_REPOSITORY=str(mlt / "lib" / "mlt"), MLT_DATA=str(mlt / "share" / "mlt"),
               PATH=f"{mlt};D:\\dev-pixane\\deps\\vcpkg_installed\\x64-windows\\bin;{os.environ['PATH']}")
    subprocess.run([str(mlt / "melt.exe"), "-profile", "atsc_1080p_2398",
                    str(SOURCES / VIDEOS["bateau.mp4"][0]), "out=47", "-track", str(png), "out=47",
                    "-transition", "composite", "a_track=0", "b_track=1", "-consumer", f"avformat:{sortie}",
                    "vcodec=h264_nvenc", "vb=25M", "an=1"], env=env, check=True, capture_output=True)
    png.unlink()


def melt(*arguments) -> None:
    mlt = Path(r"D:\dev-pixane\mlt")
    env = dict(os.environ, MLT_REPOSITORY=str(mlt / "lib" / "mlt"), MLT_DATA=str(mlt / "share" / "mlt"),
               PATH=f"{mlt};D:\\dev-pixane\\deps\\vcpkg_installed\\x64-windows\\bin;{os.environ['PATH']}")
    subprocess.run([str(mlt / "melt.exe"), *map(str, arguments)], env=env, check=True, capture_output=True)


def video_deux_titres(sortie: Path, langue: str) -> None:
    """Le bateau, 8 s, avec deux titres l'un après l'autre (pour « Chercher dans tout le clip »)."""
    from PIL import Image, ImageDraw, ImageFont
    titres = ("Mes vacances en mer", "Le retour au port") if langue == "fr" else ("My holiday at sea", "Back to the harbour")
    pngs = []
    for i, titre in enumerate(titres):
        calque = Image.new("RGBA", (1920, 1080), (0, 0, 0, 0))
        ImageDraw.Draw(calque).text((960, 930 if i == 0 else 150), titre, fill="white", anchor="mm", stroke_width=3,
                                    font=ImageFont.truetype(r"C:\Windows\Fonts\segoeuib.ttf", 84), stroke_fill="black")
        pngs.append(sortie.with_name(f"titre-{i}.png"))
        calque.save(pngs[-1])
    melt("-profile", "atsc_1080p_2398", SOURCES / VIDEOS["bateau.mp4"][0], "out=191",
         "-track", "-blank", 23, pngs[0], "out=27", "-track", "-blank", 107, pngs[1], "out=27",
         "-transition", "composite", "a_track=0", "b_track=1", "-transition", "composite", "a_track=0", "b_track=2",
         "-consumer", f"avformat:{sortie}", "vcodec=h264_nvenc", "vb=25M", "an=1")
    for f in pngs:
        f.unlink()


def video_51(sortie: Path, langue: str) -> None:
    """Le bateau, 12 s, avec deux pistes de son : 5.1 et stéréo (la musique, la voix par-dessus)."""
    stereo, deux = sortie.with_name("deux-sons-stereo.mkv"), sortie.with_name("deux-sons-5-1.mkv")
    voix = VIDEOS["voix.mp3"][0][0 if langue == "fr" else 1]
    melt("-profile", "atsc_1080p_24", SOURCES / VIDEOS["bateau.mp4"][0], "out=287", "-track", SOURCES / VIDEOS["musique.mp3"][0], "in=480", "out=767",
         "-track", SOURCES / voix, "out=287", "-transition", "mix", "a_track=0", "b_track=1", "always_active=1", "sum=1",
         "-transition", "mix", "a_track=0", "b_track=2", "always_active=1", "sum=1",
         "-consumer", f"avformat:{stereo}", "vcodec=h264_nvenc", "vb=8M", "acodec=flac", "ar=48000", "ac=2")
    subprocess.run([str(RACINE / "build" / "pixane-export.exe"), str(stereo), str(deux), "ajouter_51=simple", "surround_arriere=60",
                    "f=matroska", "acodec=ac3", "ab=640"], check=True, capture_output=True)
    stereo.unlink()
    deux.replace(sortie)


def petite_video(sortie: Path) -> None:
    """La côte en 320 × 180, 4 s : une « vieille vidéo » à agrandir."""
    provisoire = sortie.with_name("petite.mp4")  # melt ne lit pas les accents dans un nom de fichier
    melt("-profile", "atsc_1080p_24", SOURCES / VIDEOS["cote.mp4"][0], "out=95", "-consumer", f"avformat:{provisoire}",
         "width=320", "height=180", "vcodec=libopenh264", "vb=3M", "an=1")
    provisoire.replace(sortie)


def pack_exemple(langue: str) -> Path:
    """Pack d'exemple pour le tutoriel « Packs », posé dans le dossier des essais (jamais dans les vrais packs)."""
    fr = langue == "fr"
    racine = Path(os.environ["LOCALAPPDATA"]) / "Pixane" / "Pixane Video" / "packs-essais" / REGLAGES
    shutil.rmtree(racine, ignore_errors=True)
    pack = racine / ("Pack vacances" if fr else "Holiday pack")
    (pack / "LUT").mkdir(parents=True)
    for nom, (r, v, b) in {("Soleil du soir" if fr else "Evening sun"): (1.08, 1.0, 0.86),
                           ("Matin frais" if fr else "Cool morning"): (0.92, 1.0, 1.08)}.items():
        lignes = ["LUT_3D_SIZE 2"] + [f"{min(1, i * r):.3f} {min(1, j * v):.3f} {min(1, k * b):.3f}"
                                      for k in (0, 1) for j in (0, 1) for i in (0, 1)]
        (pack / "LUT" / f"{nom}.cube").write_text("\n".join(lignes) + "\n", encoding="utf-8")
    (pack / "Animations").mkdir()
    animation_lottie(pack / "Animations" / ("Bouton.json" if fr else "Button.json"))
    (pack / "pack.json").write_text(json.dumps({
        "nom": pack.name, "auteur": "Pixane", "licence": "CC-BY-4.0", "version": "1.0",
        "description": "Couleurs et animation pour les vidéos de vacances" if fr else "Colours and animation for holiday videos",
    }, ensure_ascii=False), encoding="utf-8")
    return racine


def fond_vert(sortie: Path):
    """Clip de 10 s fabriqué pour le tutoriel « Fond vert » : le logo de Pixane Video glisse sur un vert de studio."""
    mlt = Path(r"D:\dev-pixane\mlt")
    env = dict(os.environ, MLT_REPOSITORY=str(mlt / "lib" / "mlt"), MLT_DATA=str(mlt / "share" / "mlt"),
               PATH=f"{mlt};D:\\dev-pixane\\deps\\vcpkg_installed\\x64-windows\\bin;{os.environ['PATH']}")
    logo = Path(__file__).resolve().parents[2] / "ressources" / "pixane-video-256.png"
    subprocess.run([str(mlt / "melt.exe"), "-profile", "atsc_1080p_24", "color:0x00b140ff", "out=239",
                    "-track", str(logo), "out=239",
                    "-transition", "composite", "a_track=0", "b_track=1", "fill=1", "distort=0",
                    "geometry=0=8%/30%:30%x40%;239=62%/30%:30%x40%",
                    "-consumer", f"avformat:{sortie}", "vcodec=h264_nvenc", "vb=20M", "an=1"],
                   env=env, check=True, capture_output=True)


def prise_camera(sortie: Path, video: str, decalage: float):
    """Prise fabriquée pour le tutoriel « Multicaméra » : une vidéo de 15 s avec la même musique, décalée de
    « decalage » secondes (comme une caméra lancée un peu plus tard)."""
    mlt = Path(r"D:\dev-pixane\mlt")
    env = dict(os.environ, MLT_REPOSITORY=str(mlt / "lib" / "mlt"), MLT_DATA=str(mlt / "share" / "mlt"),
               PATH=f"{mlt};D:\\dev-pixane\\deps\\vcpkg_installed\\x64-windows\\bin;{os.environ['PATH']}")
    debut = int(round(decalage * 24))
    subprocess.run([str(mlt / "melt.exe"), "-profile", "atsc_1080p_24", str(SOURCES / VIDEOS[video][0]), "out=359",
                    "-audio-track", str(SOURCES / VIDEOS["musique.mp3"][0]), f"in={debut}", f"out={debut + 359}",
                    "-consumer", f"avformat:{sortie}", "vcodec=h264_nvenc", "vb=12M", "acodec=aac", "ab=192k"],
                   env=env, check=True, capture_output=True)


PRISES = {"camera1.mp4": ("bateau.mp4", 0.0), "camera2.mp4": ("voilier.mp4", 2.5), "camera3.mp4": ("cote.mp4", 1.2)}


def animation_lottie(sortie: Path):
    """Animation Lottie écrite pour le tutoriel « Lottie » : un bouton lecture bleu qui rebondit, une onde autour."""
    def tr():
        return {"ty": "tr", "p": {"a": 0, "k": [0, 0]}, "a": {"a": 0, "k": [0, 0]}, "s": {"a": 0, "k": [100, 100]},
                "r": {"a": 0, "k": 0}, "o": {"a": 0, "k": 100}}

    def rebond(debut):  # clés à partir de l'image 0 (rebond dès le début)
        return {"a": 1, "k": [{"t": debut, "s": [0, 0, 100], "i": {"x": [0.3], "y": [1.5]}, "o": {"x": [0.5], "y": [0]}},
                              {"t": debut + 16, "s": [100, 100, 100]}]}

    def calque(ind, nom, formes, echelle, opacite=None):
        return {"ddd": 0, "ind": ind, "ty": 4, "nm": nom, "sr": 1, "ao": 0, "ip": 0, "op": 60, "st": 0, "bm": 0,
                "ks": {"o": opacite or {"a": 0, "k": 100}, "r": {"a": 0, "k": 0}, "p": {"a": 0, "k": [256, 256, 0]},
                       "a": {"a": 0, "k": [0, 0, 0]}, "s": echelle},
                "shapes": [{"ty": "gr", "it": formes + [tr()]}]}

    triangle = [{"ty": "sr", "sy": 2, "d": 1, "pt": {"a": 0, "k": 3}, "p": {"a": 0, "k": [8, 0]},
                 "r": {"a": 0, "k": 90}, "or": {"a": 0, "k": 62}, "os": {"a": 0, "k": 0}},
                {"ty": "fl", "c": {"a": 0, "k": [1, 1, 1, 1]}, "o": {"a": 0, "k": 100}}]
    plaque = [{"ty": "el", "p": {"a": 0, "k": [0, 0]}, "s": {"a": 0, "k": [250, 250]}},
              {"ty": "fl", "c": {"a": 0, "k": [0.31, 0.49, 1, 1]}, "o": {"a": 0, "k": 100}}]
    onde = [{"ty": "el", "p": {"a": 0, "k": [0, 0]}, "s": {"a": 0, "k": [330, 330]}},
            {"ty": "st", "c": {"a": 0, "k": [1, 1, 1, 1]}, "o": {"a": 0, "k": 100}, "w": {"a": 0, "k": 8}, "lc": 2,
             "lj": 2}]
    anim = {"v": "5.7.0", "fr": 30, "ip": 0, "op": 60, "w": 512, "h": 512, "nm": "Pixane", "ddd": 0, "assets": [],
            "layers": [calque(1, "triangle", triangle, rebond(0)), calque(2, "plaque", plaque, rebond(0)),
                       calque(3, "onde", onde, {"a": 1, "k": [{"t": 0, "s": [60, 60, 100], "i": {"x": [0.2], "y": [1]},
                                                              "o": {"x": [0.4], "y": [0]}}, {"t": 40, "s": [150, 150, 100]}]},
                              {"a": 1, "k": [{"t": 0, "s": [90], "i": {"x": [0.3], "y": [1]}, "o": {"x": [0.5], "y": [0]}},
                                             {"t": 40, "s": [0]}]})]}
    sortie.write_text(json.dumps(anim), encoding="utf-8")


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
    if langue == "en":
        for fr, en in EN.items():
            texte = texte.replace(f'"{fr}"', json.dumps(en)).replace(f':{fr}"', f':{en}"')
    if "incruste.mp4" in texte:
        nom = "Vacances.mp4" if langue == "fr" else "Holiday.mp4"
        if not (videos / nom).exists():
            video_avec_texte(videos / nom, langue)
        texte = texte.replace('"incruste.mp4"', json.dumps(nom))
    if "deuxtitres.mp4" in texte:
        nom = "Vacances en mer.mp4" if langue == "fr" else "Holiday at sea.mp4"
        if not (videos / nom).exists():
            video_deux_titres(videos / nom, langue)
        texte = texte.replace('"deuxtitres.mp4"', json.dumps(nom))
    if "deuxsons.mkv" in texte:
        nom = "Sortie en mer.mkv" if langue == "fr" else "Boat trip.mkv"
        if not (videos / nom).exists():
            video_51(videos / nom, langue)
        texte = texte.replace('"deuxsons.mkv"', json.dumps(nom))
    if "petite.mp4" in texte:
        nom = "Vieille vidéo.mp4" if langue == "fr" else "Old video.mp4"
        if not (videos / nom).exists():
            petite_video(videos / nom)
        texte = texte.replace('"petite.mp4"', json.dumps(nom, ensure_ascii=False))
    for cle, (video, decalage) in PRISES.items():
        if cle in texte:
            nom = ("Caméra " if langue == "fr" else "Camera ") + cle[6] + ".mp4"
            if not (videos / nom).exists():
                provisoire = videos / f"prise-{cle}"  # melt ne lit pas les accents dans un nom de fichier
                prise_camera(provisoire, video, decalage)
                provisoire.replace(videos / nom)
            texte = texte.replace(f'"{cle}"', json.dumps(nom, ensure_ascii=False))
            texte = texte.replace(f'ligne:{cle[:-4]}"', f'ligne:{nom[:-4]}"').replace(f'"ligne": "{cle[:-4]}"', f'"ligne": "{nom[:-4]}"')
    if "bouton.json" in texte:
        nom = "Bouton.json" if langue == "fr" else "Button.json"
        animation_lottie(videos / nom)
        texte = texte.replace('"bouton.json"', json.dumps(nom)).replace('ligne:bouton"', f'ligne:{nom[:-5]}"')
    if "fondvert.mp4" in texte:
        nom = "Fond vert.mp4" if langue == "fr" else "Green screen.mp4"
        if not (videos / nom).exists():
            fond_vert(videos / nom)
        texte = texte.replace('"fondvert.mp4"', json.dumps(nom))
    texte = texte.replace("@EXPORTS@", (TRAVAIL / "exports").as_posix())
    texte = texte.replace("{TRAVAIL}", TRAVAIL.as_posix())
    for d in ("projets", "travail", "exports", "sauvegardes"):
        (TRAVAIL / d).mkdir(parents=True, exist_ok=True)
    for f in (TRAVAIL / "exports").iterdir():  # dossier d'essai à nous : exports de la fois précédente
        if f.is_file():
            f.unlink()
    shutil.rmtree(TRAVAIL / "travail" / "exports", ignore_errors=True)  # exportations finies gardées de la fois d'avant
    joue = TRAVAIL / f"{scenario.stem}-{langue}.json"
    joue.write_text(texte, encoding="utf-8")
    sortie = RACINE / "docs" / "tutoriels" / langue / "images"
    effacer_reglages()
    regler(langue)
    packs = pack_exemple(langue) if scenario.stem == "54" else None
    shutil.rmtree(TRAVAIL / "projets" / ("IA" if langue == "fr" else "AI"), ignore_errors=True)  # agrandis la fois d'avant
    if scenario.stem in RECENTS:  # menu Projets récents : noms d'exemple (aucun fichier ouvert)
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, CLE + "\projets") as k:
            noms = [TRAVAIL / "projets" / f"{n}.pixvid" for n in RECENTS[scenario.stem][langue]]
            for f in noms:  # vides : seulement pour que les lignes du menu soient actives
                f.touch()
            winreg.SetValueEx(k, "recents", 0, winreg.REG_MULTI_SZ, [f.as_posix() for f in noms])
    env = dict(os.environ, PIXANE_REGLAGES=REGLAGES, PIXANE_TUTO=str(joue), PIXANE_TUTO_SORTIE=str(sortie),
               PIXANE_TUTO_VIDEOS=str(videos), QT_SCALE_FACTOR="1")
    # délai : 50 min par défaut ; plus pour un long calcul IA (PIXANE_TUTO_DELAI, en secondes)
    delai = int(os.environ.get("PIXANE_TUTO_DELAI", "3000"))
    p = subprocess.Popen([str(RACINE / "build" / "Pixane Video.exe")], env=env, cwd=RACINE / "build",
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, encoding="utf-8", errors="replace")
    try:
        sortie_std, erreurs = p.communicate(timeout=delai)
        print(f"--- {scenario.stem} {langue} : code {p.returncode}\n{sortie_std}{erreurs[-3000:]}")
        return p.returncode == 0
    except subprocess.TimeoutExpired:
        # trop long : fermé proprement (comme la croix de la fenêtre), pour que Pixane Video arrête ses calculs et son
        # moteur IA ; coupé seulement s'il ne se ferme pas en 2 minutes
        subprocess.run(["taskkill", "/PID", str(p.pid)], capture_output=True)
        try:
            sortie_std, erreurs = p.communicate(timeout=120)
        except subprocess.TimeoutExpired:
            p.kill()
            sortie_std, erreurs = p.communicate()
        print(f"--- {scenario.stem} {langue} : trop long (plus de {delai} s), fermé\n{sortie_std}\n{erreurs[-3000:]}")
        return False
    finally:
        effacer_reglages()
        if packs:
            shutil.rmtree(packs, ignore_errors=True)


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
