# Suite Pixane — outil de l'auteur (jamais livré) : clé de signature des mises à jour et signature d'une version.
#
#   python outils/signature_pixane.py cle <clé publique à écrire> [<autre clé publique à écrire> ...]
#       crée la clé de la Suite (une seule fois) : clé privée chiffrée par une phrase secrète dans
#       %USERPROFILE%\Pixane-cle, clé publique recopiée dans chaque logiciel (elle n'est pas secrète)
#   python outils/signature_pixane.py video <dossier de Pixane Video>   (ou : photo <dossier de Pixane Photo>)
#       signe l'installateur de la version actuelle (publication\installateur\Pixane-…-Setup-<version>-64bits.exe)
#   python outils/signature_pixane.py signer <produit> <version> <clé publique> <fichier> [<fichier> ...]
#       écrit à côté du premier fichier « pixane-maj.json » (produit, version, nom, taille et empreinte SHA-256 de
#       chaque fichier) et « pixane-maj.json.sig » (signature de ce fichier, ECDSA P-256 / SHA-256, en base64, r||s)
#
# La phrase secrète est tapée par l'auteur, jamais affichée ni enregistrée. Bibliothèque « cryptography »
# (Apache-2.0 / BSD), seulement chez l'auteur.
import base64
import re
import getpass
import hashlib
import json
import os
import sys

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature, encode_dss_signature

# essais automatiques seulement : un autre dossier et une phrase donnée (jamais pour la vraie clé)
DOSSIER_CLE = os.environ.get("PIXANE_ESSAI_DOSSIER_CLE") or os.path.join(os.path.expanduser("~"), "Pixane-cle")
CLE_PRIVEE = os.path.join(DOSSIER_CLE, "pixane-cle-privee.pem")
MANIFESTE = "pixane-maj.json"


def phrase_secrete(invite):
    if os.environ.get("PIXANE_ESSAI_DOSSIER_CLE") and os.environ.get("PIXANE_ESSAI_PHRASE"):
        return os.environ["PIXANE_ESSAI_PHRASE"]
    return getpass.getpass(invite)


def echec(message):
    print(message)
    return 1


def creer_cle(publiques):
    if os.path.exists(CLE_PRIVEE):
        return echec(f"Une clé existe déjà : {CLE_PRIVEE}\nElle n'est pas remplacée : les logiciels installés ne "
                     "reconnaîtraient pas la nouvelle.")
    for p in publiques:
        if os.path.exists(p):
            return echec(f"Ce logiciel a déjà une clé publique : {p}")
    print("Choisis une phrase secrète longue (16 caractères au moins). Rien ne s'affiche pendant que tu tapes.")
    phrase = phrase_secrete("Phrase secrète : ")
    if len(phrase) < 16:
        return echec("Trop courte : 16 caractères au moins.")
    if phrase != phrase_secrete("Encore une fois : "):
        return echec("Les deux phrases sont différentes.")
    cle = ec.generate_private_key(ec.SECP256R1())
    privee = cle.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                               serialization.BestAvailableEncryption(phrase.encode("utf-8")))
    publique = cle.public_key().public_bytes(serialization.Encoding.PEM,
                                             serialization.PublicFormat.SubjectPublicKeyInfo)
    os.makedirs(DOSSIER_CLE, exist_ok=True)
    with open(CLE_PRIVEE, "wb") as f:
        f.write(privee)
    for p in publiques:
        os.makedirs(os.path.dirname(os.path.abspath(p)), exist_ok=True)
        with open(p, "wb") as f:
            f.write(publique)
    print(f"\nClé privée (chiffrée) : {CLE_PRIVEE}\n  -> fais-en une copie sur une clé USB, par exemple.")
    for p in publiques:
        print(f"Clé publique : {p}\n  -> elle sera dans le logiciel, elle n'est pas secrète.")
    return 0


def empreinte(chemin):
    h = hashlib.sha256()
    with open(chemin, "rb") as f:
        for morceau in iter(lambda: f.read(1 << 20), b""):
            h.update(morceau)
    return h.hexdigest()


def signer(produit, version, publique, fichiers):
    if not os.path.exists(CLE_PRIVEE):
        return echec("Pas de clé : lance d'abord creer-cle.cmd.")
    if not os.path.exists(publique):
        return echec(f"Pas de clé publique dans ce logiciel : {publique}")
    manque = [f for f in fichiers if not os.path.isfile(f)]
    if manque:
        return echec("Fichier introuvable : " + ", ".join(manque))
    manifeste = {
        "produit": produit,
        "version": version,
        "fichiers": [{"nom": os.path.basename(f), "taille": os.path.getsize(f), "sha256": empreinte(f)} for f in fichiers],
    }
    donnees = (json.dumps(manifeste, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    try:
        with open(CLE_PRIVEE, "rb") as f:
            cle = serialization.load_pem_private_key(f.read(), phrase_secrete("Phrase secrète : ").encode("utf-8"))
    except (ValueError, TypeError):
        return echec("Phrase secrète fausse, ou clé abîmée.")
    r, s = decode_dss_signature(cle.sign(donnees, ec.ECDSA(hashes.SHA256())))
    brute = r.to_bytes(32, "big") + s.to_bytes(32, "big")  # forme r||s, celle de Windows (CNG)
    with open(publique, "rb") as f:
        cle_publique = serialization.load_pem_public_key(f.read())
    try:  # la clé est-elle bien celle du logiciel ?
        cle_publique.verify(encode_dss_signature(r, s), donnees, ec.ECDSA(hashes.SHA256()))
    except InvalidSignature:
        return echec("Cette clé n'est pas celle du logiciel (clé publique différente).")
    dossier = os.path.dirname(os.path.abspath(fichiers[0]))
    with open(os.path.join(dossier, MANIFESTE), "wb") as f:
        f.write(donnees)
    with open(os.path.join(dossier, MANIFESTE + ".sig"), "w", encoding="ascii") as f:
        f.write(base64.b64encode(brute).decode("ascii") + "\n")
    print(f"Signé : {produit} {version} ({', '.join(os.path.basename(f) for f in fichiers)})")
    print(f"À joindre à la version sur GitHub : {MANIFESTE} et {MANIFESTE}.sig (dans {dossier})")
    return 0


def signer_logiciel(genre, racine):
    racine = os.path.abspath(racine)
    if genre == "video":
        with open(os.path.join(racine, "CMakeLists.txt"), encoding="utf-8") as f:
            m = re.search(r"project\(PixaneVideo VERSION ([0-9.]+)", f.read())
        produit, publique, nom = "Pixane Video", os.path.join(racine, "ressources", "cle-publique-maj.pem"), "Video"
    elif genre == "motion":
        with open(os.path.join(racine, "CMakeLists.txt"), encoding="utf-8") as f:
            m = re.search(r"project\(PixaneMotion VERSION ([0-9.]+)", f.read())
        produit, publique, nom = "Pixane Motion", os.path.join(racine, "ressources", "cle-publique-maj.pem"), "Motion"
    else:
        with open(os.path.join(racine, "pixane", "__init__.py"), encoding="utf-8") as f:
            m = re.search(r'__version__\s*=\s*"([0-9.]+)"', f.read())
        produit, publique, nom = "Pixane Photo", os.path.join(racine, "pixane", "cle-publique-maj.pem"), "Photo"
    if not m:
        return echec(f"Numéro de version introuvable dans {racine}")
    version = m.group(1)
    installateur = os.path.join(racine, "publication", "installateur", f"Pixane-{nom}-Setup-{version}-64bits.exe")
    return signer(produit, version, publique, [installateur])


def main(args):
    if args[:1] == ["cle"] and len(args) >= 2:
        return creer_cle(args[1:])
    if args[:1] in (["video"], ["photo"], ["motion"]) and len(args) == 2:
        return signer_logiciel(args[0], args[1])
    if args[:1] == ["signer"] and len(args) >= 5:
        return signer(args[1], args[2], args[3], args[4:])
    return echec("Utilisation : creer-cle.cmd ou signer-version.cmd")


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
