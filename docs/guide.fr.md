# Guide de Pixane Video

*Version 0.2.0 — premier squelette, en cours de développement.*

## La fenêtre

- **MÉDIAS** (à gauche) : les fichiers importés, avec une vignette.
- **Moniteur** (au centre) : l'image du montage, le temps (heures:minutes:secondes:image) et les boutons de lecture.
- **PROPRIÉTÉS** (à droite) : les informations du média choisi (durée, taille de l'image, cadence, codecs).
- **LIGNE DE TEMPS** (en bas) : la piste **V1** (vidéo, avec le son du fichier) et la piste **A1** (son, pour la
  musique plus tard).

Chaque panneau peut être caché ou remis par le menu **Affichage**.

## Importer des médias

- **Fichier > Importer des médias…** (Ctrl+I), le bouton **Importer…**, ou glisser des fichiers depuis l'Explorateur
  dans le panneau MÉDIAS.
- Vidéos : MP4, MKV, MOV, AVI, WebM, MTS, MPEG, WMV… ; sons : MP3, WAV, FLAC, M4A/AAC, Ogg, Opus, WMA, AIFF, AC3… ;
  images : JPG, PNG, BMP, TIFF, WebP.
- On peut aussi ouvrir un fichier avec Pixane Video (clic droit > Ouvrir avec) : il arrive dans MÉDIAS.

## Poser un média sur la ligne de temps

- **Double-clic** sur la vignette, le bouton **Sur la ligne de temps**, ou clic droit > **Poser sur la ligne de temps**.
- Le média se place à la fin de la piste V1. Une image fixe dure 5 secondes.
- Le **premier clip vidéo** décide de la taille de l'image et de la cadence du montage (affichées en bas à droite).

## Lire et se déplacer

| Action | Touche |
|---|---|
| Lecture / pause | Espace |
| Image précédente / suivante | ← / → |
| Début / fin du montage | Début / Fin |
| Zoom avant / arrière sur la ligne de temps | Ctrl + molette, Ctrl++ / Ctrl+- |
| Voir tout le montage | Ctrl+0 |

Cliquer ou glisser sur la ligne de temps déplace la tête de lecture.

## Monter : couper, déplacer, rogner

- **Choisir un clip** : clic dessus (il devient plus foncé, avec un bord épais).
- **Couper** à la tête de lecture : **Ctrl+K** ou **S**, ou le bouton ciseaux. Le clip sous la tête de lecture est
  coupé en deux morceaux indépendants.
- **Déplacer** : glisser le clip. À sa nouvelle place, il **écrase** ce qui s'y trouvait (le clip touché est
  raccourci ou coupé). Sa place d'origine est montrée en pointillé pendant le glissement.
- **Rogner** : approcher la souris d'un bord du clip (le curseur devient ↔), puis glisser. On ne peut pas aller
  au-delà du début ou de la fin du fichier, ni sur le clip voisin.
- **Magnétisme** (bouton aimant, touche **N**) : en glissant, les bords s'aimantent au début du montage, à la tête
  de lecture et aux bords des autres clips (un trait pointillé montre le repère atteint).
- **Supprimer** le clip choisi : **Suppr** (laisse un espace vide) ; **Maj+Suppr** : supprimer et refermer
  l'espace (les clips suivants reculent).
- **Annuler / Rétablir** : **Ctrl+Z** / **Ctrl+Y** (ou Ctrl+Maj+Z). Le menu Édition indique ce qui sera annulé.

## Thème

**Affichage > Thème** : comme Windows, clair ou sombre ; le bouton soleil / lune bascule entre les deux. La couleur
d'accent est celle de Windows.

## Langue

**Affichage > Langue** : comme Windows (français si Windows est en français, sinon anglais), Français ou English.
La nouvelle langue est utilisée au prochain démarrage.
