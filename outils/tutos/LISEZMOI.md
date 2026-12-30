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
| `{"points_volume": "A1:0", "points": [[4, 0], [5, -12]]}` | points de volume (seconde du montage, dB) |
| `{"enlever": "V1:0", "mode": 1}` | fenêtre « Enlever un texte » (`1`) ou « un élément » (`3`) ; vidéo `incruste.mp4` fabriquée (et `fondvert.mp4` : le logo qui glisse sur du vert) |
| `{"tracer": [0.4, 0.3, 0.6, 0.7]}` | rectangle tracé sur l'image de la fenêtre « Enlever » |
| `{"choisir_piste": "V1"}` | tous les clips de la piste |
| `{"assistant": "add_title", "args": {…}}` | une action de l'assistant IA, sans vrai branchement (`"clip": "V1:0"` donne l'identifiant ; `{"fr": …, "en": …}` : un texte par langue) |
| `{"voix": "A1:0", "mode": "sans_voix"}` | « Voix et musique (IA) » (`sans_voix`, `voix`, ou vide) |
| `{"action": "Ctrl+K"}` | un raccourci, ou le texte français du menu |
| `{"menu": ["&Montage", "Ajouter un titre"]}` | menus montrés dans les captures (`[]` : fermés) |
| `{"onglet": "dock_transitions"}` | met un panneau devant |
| `{"page": "Sauvegarde"}` | onglet de la fenêtre ouverte (Préférences) |
| `{"carte": "etalonnage"}` | ouvre une carte de PROPRIÉTÉS (place, couleurs, etalonnage, effets, masque, volume, vitesse, fondus, titre, visualiseur…) |
| `{"cacher": "dock_assistant"}` | ferme un panneau |
| `{"voir": "champ:QDoubleSpinBox:9"}` | fait défiler le panneau jusqu'au champ ou au bouton |
| `{"clic": "Importer…"}` / `{"ligne": "YouTube"}` | bouton / ligne d'une liste ou d'un arbre (catégories ouvertes ; `"deplier": true` ouvre la ligne) |
| `{"ecrire": {"fr": "…", "en": "…"}, "dans": "QPlainTextEdit", "n": 0}` | remplit un champ |
| `{"zoom": "tout"}`, `{"taille": [1400, 860]}`, `{"panneau": "dock_ligne_temps", "a": 260}` | présentation |
| `{"pause": 500}`, `{"fermer": true}`, `{"attendre_export": true}` | attendre, fermer la fenêtre ouverte, fin d'export |
| `{"attendre_bouton": "Montrer"}`, `{"attendre_fermee": true}` | attendre la fin réelle d'un calcul : ce bouton est là, ou plus aucune fenêtre ouverte |
| `{"ligne": "", "rang": 2, "cocher": true}` | la 3e ligne d'une liste, sans connaître son texte |
| `{"autres": [{"fr": "Titre.aep", "en": "Title.aep"}]}` | le message des fichiers d'autres logiciels |
| `{"pixmot": {"fr": "…", "en": "…"}}` | comme si Pixane Motion avait ajouté ce titre au clip envoyé, puis retour dans la fenêtre (n° 59 : `PIXANE_MOTION`) ; `{TRAVAIL}` : dossier des captures |
| `{"ajout51": ["cote.mp4"]}` | vidéos dans la fenêtre « Ajouter un 5.1 à des vidéos finies » ouverte |
| `{"capture": "01-1", "zone": […], "marge": 20, "marques": […], "fleches": […]}` | image |

Marques : `{"cible": "action:Ctrl+I", "n": "1"}` ; flèches : `["ligne:Côte", "clip:V1:0"]`.

Cibles : `dock:dock_medias`, `onglet:MÉDIAS`, `action:Ctrl+I` (bouton de la barre), `bouton:Importer…`,
`ligne:…` (liste ou arbre), `cle:QDoubleSpinBox:10` (losange d'image clé du champ ; commande `{"cle": "QDoubleSpinBox:10"}` pour le cliquer) ; `{"glisser": [x0, y0, x1, y1], "dans": "RoueCouleur", "n": 0}` tire la souris dans un élément (parts de sa taille), `{"ligne": "…", "cocher": true}` coche la case d'une ligne, `{"angle": 2}` change de caméra (multicaméra), `"fenetre": "PanneauAngles"` dans une capture prend une fenêtre à part, `{"ecrire": "60", "dans": "QSlider", "n": 0}` règle un curseur, `champ:QDoubleSpinBox@Zoom à la fin` (et `"dans": "QDoubleSpinBox@Zoom à la fin"`) désigne un champ par le nom de sa ligne, plus sûr qu'un numéro qui change quand un réglage est ajouté, `{"verrou": "A1"}` verrouille une piste, `{"clic_droit": "V1:0"}` ouvre le menu du clic droit d'un clip (dessiné dans la capture), `{"menu_choisir": "Vitesse et durée…"}` choisit une de ses lignes, `{"sous_menu": "Son"}` ouvre un sous-menu du menu du clic droit, `{"canal": "A1:0:2:volume", "de": 0.75, "a": 0.84}` tire la souris sur un canal d'un clip 5.1 (`muet`, `seul`, `volume` ; `A1:0:-1` : la flèche ; cible `canal:…`), `deuxsons.mkv` est une vidéo avec un 5.1 et une stéréo, `{"son_piste": "A1"}` ouvre l'égaliseur et le compresseur de la piste, `{"renommer": "Microphone", "n": 0}` remplace le texte du choix d'une liste (ne jamais montrer le nom d'un appareil de l'ordinateur), `champ:QPlainTextEdit:0`, `classe:EcranVideo`, `objet:affichage_medias`, `clip:V1:0`, `coupe:V1:0` (fin du clip),
`transition:0`, `tete`, `menu:&Fichier`, `element:Exporter…` (menu ouvert). Textes en français : ils sont traduits.

Plusieurs captures en même temps : donner à chacune un `PIXANE_TUTO_NOM` (réglages) et un `PIXANE_TUTO_TRAVAIL` (dossier) à
elle ; 4 au plus. Le n° 47 prend toute la mémoire (IA vidéo) : le jouer **seul**, avec `PIXANE_TUTO_DELAI=1500`.

## Faire un nouveau tutoriel (style validé sur le n° 1)

1. Lire le chapitre du guide (`docs/guide.fr.md`) et vérifier dans le code les vrais noms des menus et des boutons.
2. Écrire `outils/tutos/NN.json`, jouer `captures.py NN`, puis **regarder chaque image** dans les deux langues.
3. Écrire `docs/tutoriels/fr/NN-nom.md` et `docs/tutoriels/en/NN-name.md` : titre `# N. …`, **But**, **Il faut**,
   **Durée**, étapes en `## Étape 1 : …` (puces courtes à l'infinitif, pas de liste numérotée coupée par une image),
   images seules sur leur ligne, `## Si ça ne marche pas`, puis les auteurs des vidéos vues (Pexels).
   Les numéros (**1**, **2**) du texte sont ceux des marques. Noms anglais des boutons : `ressources/langues/en.json`.
4. Aucun chemin personnel dans une image (remplir les champs Dossier) ; pas de comparaison avec un autre logiciel.
5. Cocher dans `docs/FEUILLE_DE_ROUTE.md`, ligne dans `docs/A_PUBLIER.md`, journal, commit local.

La version d'essai `build\Pixane Video.exe` doit être fermée pour compiler ; la version installée peut rester ouverte.
Un défaut du logiciel trouvé en route : le signaler et demander avant de corriger.
Auteurs : bateau = Los Muertos Crew, cote = Serg Alesenko, ville = Corentin Jacquemaire, voilier = Efrem Efre,
marcheur = Pavel Danilyuk.
Musique : « lo-fi music » de BLESKSOUND (Pixabay, n° 640993). Chansons (Pixabay) : français,
« La bêtise humaine » de vjgalaxy (n° 481042) ; anglais, « Meet You Again » de phillbuck (n° 219500).
Voix (Pixabay, freesound_community) : français, n° 27768 (14 s) ; anglais, n° 56795 (96 s, texte triste vers la
fin : n'utiliser que les 12 premières secondes).

Captures des README : `captures.py readme`, puis convertir les deux `readme-1.webp` en `installateur/images/capture-fr.png` et `capture-en.png`.
