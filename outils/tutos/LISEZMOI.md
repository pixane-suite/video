# Captures des tutoriels

`python outils/tutos/captures.py 01` rejoue le scénario `outils/tutos/01.json` en français puis en anglais et écrit les
images dans `docs/tutoriels/fr/images` et `docs/tutoriels/en/images` (WebP). Sans numéro : tous les scénarios.
Ajouter `fr` ou `en` pour une seule langue.

Le logiciel (`build\Pixane Video.exe`) tourne hors de l'écran avec des réglages et des dossiers à part, effacés à la fin.
Il photographie seulement ses propres fenêtres, jamais l'écran.

## Commandes (une par étape)

| Commande | Effet |
|---|---|
| `{"importer": ["cote.mp4"]}` | importe dans MÉDIAS (noms : voir VIDEOS dans captures.py) |
| `{"poser": "cote.mp4", "cadrage": "remplir", "piste": "V1", "debut": 3}` | pose un clip (sans `debut` : à la fin) |
| `{"tete": 4.5}` | tête de lecture, en secondes |
| `{"choisir": "V1:0"}` | choisit le 1er clip de V1 (`transition:0`, ou `""` pour rien) |
| `{"rogner": "V1:0", "gauche": false, "a": 6}` / `{"deplacer": "V2:0", "a": 1}` | comme à la souris |
| `{"action": "Ctrl+K"}` | un raccourci, ou le texte français du menu |
| `{"menu": ["&Montage", "Ajouter un titre"]}` | menus montrés dans les captures (`[]` : fermés) |
| `{"onglet": "dock_transitions"}` | met un panneau devant |
| `{"clic": "Importer…"}` / `{"ligne": "YouTube"}` | bouton / ligne d'une liste |
| `{"ecrire": {"fr": "…", "en": "…"}, "dans": "QPlainTextEdit", "n": 0}` | remplit un champ |
| `{"zoom": "tout"}`, `{"taille": [1400, 860]}`, `{"panneau": "dock_ligne_temps", "a": 260}` | présentation |
| `{"pause": 500}`, `{"fermer": true}`, `{"attendre_export": true}` | attendre, fermer la fenêtre ouverte, fin d'export |
| `{"capture": "01-1", "zone": […], "marge": 20, "marques": […], "fleches": […]}` | image |

Marques : `{"cible": "action:Ctrl+I", "n": "1"}` ; flèches : `["ligne:Côte", "clip:V1:0"]`.

Cibles : `dock:dock_medias`, `onglet:MÉDIAS`, `action:Ctrl+I` (bouton de la barre), `bouton:Importer…`,
`ligne:…` (liste), `champ:QPlainTextEdit:0`, `classe:EcranVideo`, `clip:V1:0`, `coupe:V1:0` (fin du clip),
`transition:0`, `tete`, `menu:&Fichier`, `element:Exporter…` (menu ouvert). Textes en français : ils sont traduits.
