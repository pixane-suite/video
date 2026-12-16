"""Vérifie les traductions de Pixane Video : chaque texte passé à tr("…") dans le code C++ (src/) doit exister dans
chaque fichier de langue (ressources/langues/*.json), avec les mêmes %1, %2, %n. Signale aussi les traductions
qui ne servent plus. Même principe que tests/essai_langues.py de Pixane Photo.
Usage : python outils/essai_langues.py [--manquants]   (--manquants : textes à traduire, au format json)"""
import json
import io
import re
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parents[1]
CODE = RACINE / "src"
LANGUES = RACINE / "ressources" / "langues"

CHAINE = r'"(?:[^"\\]|\\.)*"'
# tr("a" "b", "précision", n) : une ou plusieurs chaînes collées, puis éventuellement la précision
APPEL = re.compile(r'\btr\(\s*((?:' + CHAINE + r'\s*)+)(?:,\s*(' + CHAINE + r'|nullptr))?')


def lire_chaines(bloc: str) -> str:
    morceaux = re.findall(CHAINE, bloc)
    return "".join(json.loads(m) for m in morceaux)  # les échappements C++ simples sont ceux du json


def textes_du_code() -> set[str]:
    cles = set()
    for f in sorted(CODE.glob("*.cpp")) + sorted(CODE.glob("*.h")):
        for m in APPEL.finditer(f.read_text(encoding="utf-8")):
            cle = lire_chaines(m.group(1))
            if m.group(2) and m.group(2) != "nullptr":
                cle += "|" + json.loads(m.group(2))
            cles.add(cle)
    return cles


def marques(t: str) -> list[str]:
    return sorted(re.findall(r"%(?:\d+|n)", t))


def reperes(t: str) -> set[str]:
    """Repères comme langue::memesReperes : %1, %L1 (= %1), %n ; chacun compté une fois."""
    return {m[1] and str(int(m[1])) or "n" for m in re.findall(r"%(L?(\d{1,2})|n)", t)}


CODE_LANGUE = re.compile(r"^[a-z]{2,3}(-[A-Z]{2})?$")


def main() -> int:
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
    code = textes_du_code()
    erreurs = 0
    qrc = (RACINE / "ressources" / "ressources.qrc").read_text(encoding="utf-8")
    livrees = set()
    for fichier in sorted(LANGUES.glob("*.json")):
        textes = json.loads(fichier.read_text(encoding="utf-8"))
        code_ = fichier.stem
        livrees.add(code_)
        if f"langues/{fichier.name}" not in qrc:
            print(f"{fichier.name} : ERREUR, absent de ressources/ressources.qrc (pas intégré au programme)")
            erreurs += 1
        if code_ != "en":
            # langue traduite par un utilisateur : code valable, aucun texte inconnu, mêmes repères que le français ;
            # des textes peuvent manquer (ils s'affichent en anglais)
            mauvais_code = not CODE_LANGUE.match(code_) or code_ == "fr"
            inconnus = sorted(textes.keys() - code)
            abimes = sorted(k for k in textes.keys() & code if reperes(k.split("|")[0]) != reperes(textes[k]))
            print(f"{fichier.name} : {len(textes.keys() & code)} / {len(code)} textes traduits "
                  f"({100 * len(textes.keys() & code) // max(1, len(code))} %), {len(inconnus)} inconnu(s), "
                  f"{len(abimes)} repère(s) différent(s){', CODE NON VALABLE' if mauvais_code else ''}")
            for k in inconnus:
                print(f"  INCONNU : {k}")
            for k in abimes:
                print(f"  REPÈRES : {k}  ->  {textes[k]}")
            erreurs += len(inconnus) + len(abimes) + mauvais_code
            continue
        manquants = sorted(code - textes.keys())
        inutiles = sorted(textes.keys() - code)
        mauvaises = sorted(k for k in code & textes.keys() if marques(k.split("|")[0]) != marques(textes[k]))
        if "--manquants" in sys.argv:
            print(json.dumps({k: "" for k in manquants}, ensure_ascii=False, indent=2))
            continue
        print(f"{fichier.name} : {len(code)} textes, {len(manquants)} manquant(s), {len(inutiles)} inutile(s), "
              f"{len(mauvaises)} marque(s) %… différente(s)")
        for k in manquants:
            print(f"  MANQUANT : {k}")
        for k in inutiles:
            print(f"  inutile : {k}")
        for k in mauvaises:
            print(f"  MARQUES : {k}  ->  {textes[k]}")
        erreurs += len(manquants) + len(mauvaises)
    # aidants : chacun a sa langue livrée
    for code_ in re.findall(r'\{QStringLiteral\("[^"]+"\),\s*QStringLiteral\("([^"]+)"\)', re.sub(r"//.*", "", (CODE / "aidants.cpp").read_text(encoding="utf-8"))):
        if code_ not in livrees:
            print(f"aidants.cpp : ERREUR, la langue « {code_} » d'un aidant n'est pas livrée")
            erreurs += 1
    return 1 if erreurs else 0


if __name__ == "__main__":
    sys.exit(main())
