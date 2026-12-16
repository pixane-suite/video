"""Prépare les fichiers de l'installateur de Pixane Video dans publication\\Pixane Video (lancé par
construire-installateur.cmd, après la compilation).
- seulement ce qu'il faut pour faire tourner Pixane Video : programme, pixane-export, DLL (Qt, MLT, FFmpeg…),
  modules MLT, extensions Qt, bibliothèque d'exécution Microsoft (C++) ; pas d'essais, pas de .pdb / .ilk ;
- licences : Licence Pixane, licences des bibliothèques (dossier « licences »), correction de MLT (LGPL) ;
- guides français et anglais ;
- publication\\version.txt : la version (lue dans CMakeLists.txt).
Vérifie aussi qu'aucune bibliothèque GPL connue ne s'est glissée (x264, x265, modules GPL de MLT)."""
import re
import shutil
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parents[1]
BUILD = RACINE / "build"
SORTIE = RACINE / "publication" / "Pixane Video"
VCPKG = Path(r"D:\dev-pixane\deps\vcpkg_installed\x64-windows\share")
FFMPEG_SRC = Path(r"D:\dev-pixane\vcpkg\buildtrees\ffmpeg\src")
MLT_SRC = Path(r"D:\dev-pixane\mlt-src")
CRT = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Redist\MSVC")

PROGRAMMES = ["Pixane Video.exe", "pixane-export.exe", "pixane-ia.exe", "pixane-capture.exe", "pixane-plugins.exe", "pixane-mcp.exe"]
WHISPER_SRC = Path(r"D:\dev-pixane\whisper-src")
DOSSIERS_QT = ["generic", "iconengines", "imageformats", "multimedia", "networkinformation", "platforms", "styles", "tls",
               "translations"]
# DLL du dossier build à ne pas livrer : outil de compilation (pkgconf), compilateur de shaders Direct3D 12
# (dxcompiler / dxil : inutiles à Pixane Video, licence Microsoft à part), copie d'icuuc.dll de Windows (déjà sur le PC)
# parakeet.dll : autre reconnaissance de la parole livrée avec whisper.cpp, pas utilisée
DLL_EXCLUES = {"pkgconf-8.dll", "dxcompiler.dll", "dxil.dll", "icuuc.dll", "parakeet.dll"}
INTERDITS = re.compile(r"x264|x265|libpostproc|mltqt|mltplusgpl|mltresample|mltrubberband|mltvidstab|mltnormalize|"
                       r"mltopenfx|mltxine|mltglaxnimate|mltfrei0r|mltmovit|mltjackrack", re.I)


def version() -> str:
    m = re.search(r"project\(PixaneVideo VERSION (\d+\.\d+\.\d+)", (RACINE / "CMakeLists.txt").read_text("utf-8"))
    if not m:
        sys.exit("version introuvable dans CMakeLists.txt")
    return m.group(1)


def copier(source: Path, cible: Path):
    cible.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, cible)


def main():
    v = version()
    if not (BUILD / "Pixane Video.exe").exists():
        sys.exit("build\\Pixane Video.exe introuvable : compiler d'abord (compiler.cmd)")
    SORTIE.mkdir(parents=True, exist_ok=True)
    for f in SORTIE.iterdir():   # vider (le dossier lui-même peut être ouvert dans l'explorateur)
        shutil.rmtree(f) if f.is_dir() else f.unlink()

    for nom in PROGRAMMES:
        copier(BUILD / nom, SORTIE / nom)
    for dll in BUILD.glob("*.dll"):
        if dll.name.lower() not in DLL_EXCLUES:
            copier(dll, SORTIE / dll.name)
    for d in DOSSIERS_QT:
        if (BUILD / d).is_dir():
            for f in (BUILD / d).rglob("*.dll"):
                copier(f, SORTIE / f.relative_to(BUILD))
            for f in (BUILD / d).rglob("*.qm"):
                copier(f, SORTIE / f.relative_to(BUILD))
    for f in (BUILD / "lib" / "mlt").glob("mlt*.dll"):
        copier(f, SORTIE / "lib" / "mlt" / f.name)
    for f in (BUILD / "share").rglob("*"):
        if f.is_file():
            copier(f, SORTIE / f.relative_to(BUILD))

    # bibliothèque d'exécution C++ de Microsoft, à côté du programme (redistribution permise par Microsoft) :
    # évite d'avoir à installer le « Visual C++ Redistributable »
    crt = sorted(CRT.glob(r"*\x64\Microsoft.VC143.CRT"))
    if not crt:
        sys.exit("bibliothèque d'exécution Microsoft (Microsoft.VC143.CRT) introuvable")
    for f in crt[-1].glob("*.dll"):
        copier(f, SORTIE / f.name)

    # licences
    copier(RACINE / "LICENSE", SORTIE / "LICENSE")
    copier(RACINE / "LICENSE.en.txt", SORTIE / "LICENSE.en.txt")
    copier(RACINE / "ressources" / "pixane-video.ico", SORTIE / "pixane-video.ico")
    lic = SORTIE / "licences"
    copier(RACINE / "installateur" / "licences-tierces.txt", lic / "LISEZMOI - READ ME.txt")
    copier(RACINE / "dependances" / "mlt-pixane.patch", lic / "mlt-pixane.patch")
    ff = sorted(FFMPEG_SRC.glob("*.clean"))
    for nom in ("COPYING.LGPLv2.1", "COPYING.LGPLv3", "COPYING.GPLv3"):
        copier(ff[-1] / nom, lic / (nom + ".txt"))
    copier(MLT_SRC / "COPYING", lic / "mlt.txt")
    copier(WHISPER_SRC / "LICENSE", lic / "whisper.cpp.txt")
    copier(Path(r"D:\dev-pixane\openfx-src") / "LICENSE.md", lic / "openfx.txt")  # HostSupport (BSD-3)
    copier(Path(r"D:/dev-pixane/vst3sdk") / "LICENSE.txt", lic / "vst3sdk.txt")  # plugins audio VST3 (MIT)
    copier(Path(r"D:/dev-pixane/clap") / "LICENSE", lic / "clap.txt")  # plugins audio CLAP (MIT)
    onnx = Path(r"D:\dev-pixane\onnx")
    copier(onnx / "ort" / "LICENSE", lic / "onnxruntime.txt")
    copier(onnx / "ort" / "ThirdPartyNotices.txt", lic / "onnxruntime-tiers.txt")
    copier(onnx / "dml" / "LICENSE.txt", lic / "directml.txt")
    ia = Path("D:/dev-pixane/deps-ia/vcpkg_installed/x64-windows/share")
    copier(ia / "opencv4" / "copyright", lic / "opencv.txt")           # OpenCV (Apache-2.0), pixane-ia
    copier(ia / "libjpeg-turbo" / "copyright", lic / "libjpeg-turbo.txt")
    for nom in ("sentencepiece", "protobuf", "abseil"):  # traduction des sous-titres (pixane-ia)
        copier(ia / nom / "copyright", lic / f"{nom}.txt")
    for d in VCPKG.iterdir():
        c = d / "copyright"
        if c.exists() and not d.name.startswith(("vcpkg", "pkgconf")):
            copier(c, lic / f"{d.name}.txt")

    # guides
    for g in ("guide.fr.md", "guide.en.md"):
        copier(RACINE / "docs" / g, SORTIE / "docs" / g)
    for f in sorted((RACINE / "docs" / "tutoriels").rglob("*")):  # tutoriels (texte et images)
        if f.suffix in (".md", ".webp"):
            copier(f, SORTIE / f.relative_to(RACINE))

    # contrôle : rien de GPL connu
    mauvais = [str(f.relative_to(SORTIE)) for f in SORTIE.rglob("*.dll") if INTERDITS.search(f.name)]
    if mauvais:
        sys.exit("bibliothèque GPL trouvée : " + ", ".join(mauvais))

    # contrôle « rien de personnel » : ni journaux, ni fichiers de plantage, ni rapports dans l'installateur
    perso = [str(f.relative_to(SORTIE)) for f in SORTIE.rglob("*")
             if f.suffix.lower() in (".log", ".dmp") or f.name.lower() in ("logs", "journaux", "crash.log")
             or f.name.startswith("Rapport Pixane")]
    if perso:
        sys.exit("fichier personnel trouvé (journal, plantage, rapport) : " + ", ".join(perso[:10]))

    (RACINE / "publication" / "version.txt").write_text(v, encoding="ascii")
    taille = sum(f.stat().st_size for f in SORTIE.rglob("*") if f.is_file())
    n = sum(1 for f in SORTIE.rglob("*") if f.is_file())
    print(f"Pixane Video {v} : {n} fichiers, {taille / 1024 / 1024:.0f} Mo dans {SORTIE}")


if __name__ == "__main__":
    main()
