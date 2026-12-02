"""Fabrique src/traduction_modeles.inc : modèles de traduction Opus-MT (université d'Helsinki) en version ONNX
(dépôts Xenova sur Hugging Face), une paire de langues par modèle, version fixée (commit), tailles et empreintes
SHA-256 des gros fichiers. Usage : python -X utf8 outils/modeles_traduction.py
Langues : sources = langues parlées reconnues ; cibles = langues des sous-titres traduits. Sans paire directe, la
traduction passe par l'anglais (source -> en -> cible)."""
import json
import urllib.request
from pathlib import Path

RACINE = Path(__file__).resolve().parents[1]
SOURCES = "fr en de es it nl ru uk ar cs da sv fi hu id vi hi zh ja ko pl tr th et".split()
CIBLES = "fr en de es it nl ru uk ar cs da sv fi hu id vi hi zh ro".split()
FICHIERS = ["onnx/encoder_model_quantized.onnx", "onnx/decoder_model_quantized.onnx", "source.spm", "target.spm",
            "vocab.json", "config.json"]


def api(url):
    req = urllib.request.Request(url, headers={"User-Agent": "PixaneVideo-outil"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def main():
    existants = {m["id"].split("opus-mt-")[1] for m in
                 api("https://huggingface.co/api/models?author=Xenova&search=opus-mt&limit=300")}
    paires = set()
    for s in SOURCES:
        if s != "en" and f"{s}-en" in existants:
            paires.add((s, "en"))
    for c in CIBLES:
        if c != "en" and f"en-{c}" in existants:
            paires.add(("en", c))
    for s in SOURCES:
        for c in CIBLES:
            if s != c and "en" not in (s, c) and f"{s}-{c}" in existants:
                paires.add((s, c))
    lignes = []
    for s, c in sorted(paires):
        depot = f"Xenova/opus-mt-{s}-{c}"
        info = api(f"https://huggingface.co/api/models/{depot}")
        rev = info["sha"]
        arbre = {f["path"]: f for f in api(f"https://huggingface.co/api/models/{depot}/tree/{rev}?recursive=true")
                 if f["type"] == "file"}
        if not all(f in arbre for f in FICHIERS):
            print("incomplet :", depot)
            continue
        try:
            lic = api(f"https://huggingface.co/api/models/Helsinki-NLP/opus-mt-{s}-{c}").get("cardData", {}).get("license", "")
        except Exception:
            lic = ""
        lic = lic or "apache-2.0"
        morceaux = []
        for f in FICHIERS:
            x = arbre[f]
            sha = x.get("lfs", {}).get("oid", "") if x.get("lfs") else ""
            morceaux.append(f'{{"{f}", {x["size"]}, "{sha}"}}')
        lignes.append(f'    {{"{s}", "{c}", "{depot}", "{rev}", "{lic}", {{{", ".join(morceaux)}}}}},')
        print(s, c, lic)
    sortie = RACINE / "src" / "traduction_modeles.inc"
    sortie.write_text("// Fabriqué par outils/modeles_traduction.py : paires Opus-MT (ONNX, dépôts Xenova), version fixée.\n"
                      "// source, cible, dépôt, commit, licence, {fichier, taille, SHA-256 (vide : petit fichier, taille vérifiée)}\n"
                      + "\n".join(lignes) + "\n", encoding="utf-8", newline="\n")
    print(len(lignes), "paires ->", sortie)


if __name__ == "__main__":
    main()
