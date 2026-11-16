# Guide de Pixane Video

*Version 0.5.0 — premier squelette, en cours de développement.*

## La fenêtre

- **MÉDIAS** (à gauche) : les fichiers importés, avec une vignette.
- **Moniteur** (au centre) : l'image du montage, le temps (heures:minutes:secondes:image) et les boutons de lecture.
- **TRANSITIONS** (onglet à côté de MÉDIAS) : les transitions, à glisser sur la ligne de temps.
- **PROPRIÉTÉS** (à droite) : les informations du média choisi, ou les réglages du clip, du titre ou de la
  transition choisis sur la ligne de temps.
- **LIGNE DE TEMPS** (en bas) : la piste **V2** (titres, au-dessus), la piste **V1** (vidéo, avec le son du fichier) et la piste **A1** (son, pour la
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

## Titres

- **Montage > Ajouter un titre** et choisir un modèle, ou **Ctrl+T** (titre centré), ou le bouton **Ajouter un titre**.
  Le titre se pose sur la piste **V2**, à la tête de lecture, au-dessus de la vidéo.
- Six modèles : **titre centré**, **titre et sous-titre**, **bandeau** (nom et lieu, en bas à gauche), **texte
  encadré**, **générique qui défile** (de bas en haut) et **machine à écrire** (les lettres apparaissent une à une).
- Le titre choisi se règle dans **PROPRIÉTÉS** : texte (plusieurs lignes), sous-titre, police, taille, gras,
  italique, couleur, contour, ombre, fond (avec transparence), position (grille de 9 places), animation d'**entrée**
  et de **sortie** (aucune, fondu, glissement, zoom), vitesse du générique et de la machine à écrire.
- Un titre se déplace, se rogne, se coupe et se supprime comme un clip. Il peut aussi aller sur la piste V1 (fond
  noir) en le glissant.
- Les titres sont dessinés par Pixane Video et gardés dans le dossier de travail
  (`%LOCALAPPDATA%\Pixane\Pixane Video\travail`).

## Fondus

- Chaque clip a un **fondu d'ouverture** et un **fondu de fermeture**, réglables dans **PROPRIÉTÉS** : durée, depuis
  / vers le **noir**, le **blanc** ou la **transparence** (on voit la piste du dessous), et « le son suit le fondu ».
- Sur la ligne de temps, le clip choisi montre deux **petites poignées rondes** en haut de ses coins : les glisser
  vers l'intérieur règle la durée du fondu (une rampe en diagonale le montre sur le clip).

## Transitions

- Une transition se pose sur une **coupe** entre deux clips qui se touchent sur la même piste.
- Panneau **TRANSITIONS** (onglet à côté de MÉDIAS) : 17 transitions avec un aperçu. **Glisser** une transition sur
  une coupe, ou **double-cliquer** dessus pour la poser sur la coupe la plus proche de la tête de lecture.
- **Ctrl+D** (ou **Montage > Ajouter une transition**) : fondu enchaîné d'une seconde sur la coupe la plus proche.
- Transitions : fondu enchaîné, passage par le noir, passage par le blanc, volets (droite, gauche, bas, haut,
  diagonale), cercle, losange, portes, horloge, stores, glissements (gauche, droite, haut), zoom. Le son passe d'un
  clip à l'autre en fondu.
- Cliquer sur la transition (bande hachurée sur la coupe) pour changer son genre ou sa durée dans **PROPRIÉTÉS** ;
  **Suppr** pour la retirer.
- La transition utilise des **images en plus** des deux fichiers, de part et d'autre de la coupe (comme dans les
  autres logiciels de montage). Si un clip utilise déjà son fichier jusqu'au bout, la transition est raccourcie, ou
  marquée en rouge « impossible ici » : rogner un peu les clips pour faire de la place. La durée du montage ne
  change pas.

## Exporter

- **Fichier → Exporter…** (**Ctrl+M**) ou le bouton **Exporter…** de la barre d'outils.
- Choisir un **préréglage** :
  - **YouTube** : MP4, H.264 haute qualité, son AAC 320 kb/s (aussi pour Vimeo, Facebook) ;
  - **Instagram / TikTok (vertical)** : MP4 en hauteur 1080 × 1920 (Reels, TikTok, Shorts) ; un montage en largeur
    reçoit des bandes noires ;
  - **Famille (fichier léger)** : MP4 en H.265, fichier environ deux fois plus petit ;
  - **Archive (très haute qualité)** : MKV, H.265 très haute qualité, son FLAC sans perte (gros fichier) ;
  - **Web ouvert (WebM)** : VP9 et Opus, format libre pour les sites web ;
  - **AV1 (MKV)** : très bonne compression, calcul plus lent.
- Choisir la **taille de l'image** (celle du montage, 4K, 1440p, 1080p ou 720p), le **nom** et le **dossier** du
  fichier (le dossier choisi est retenu pour la fois suivante).
- **Ajouter à la file d'exportation** : l'export se fait en arrière-plan, dans le panneau **EXPORTATIONS**
  (progression, temps restant). On peut continuer à monter pendant ce temps : c'est le montage tel qu'il était au
  moment du clic qui est exporté. Plusieurs exports passent l'un après l'autre.
- Dans le panneau : le bouton **dossier** montre le fichier fini dans l'Explorateur ; la **croix** annule un export
  (le fichier commencé est effacé) ou retire une ligne terminée.
- Avec une **carte graphique NVIDIA**, le H.264 et le H.265 sont calculés par la carte (très rapide). Sans elle, le
  H.264 est calculé par le processeur (OpenH264) et le H.265 est remplacé par du H.264.
- Les encodeurs « x264 / x265 » ne sont pas fournis (licence GPL, incompatible avec la Licence Pixane).

## Taille de l'interface et des icônes

- **Affichage → Taille de l'interface** : de 75 % (très compacte) à 200 %. Tout change ensemble (textes, icônes,
  boutons, panneaux), en plus de la mise à l'échelle de Windows. Utile sur un petit écran (85 % ou 75 %) ou un très
  grand écran (125 %, 150 %…). Le changement s'applique au **redémarrage** : Pixane Video propose de redémarrer tout
  de suite (le montage en cours n'est pas encore enregistrable : il serait perdu).
- **Affichage → Taille des icônes des outils** : petites, normales, grandes ou très grandes ; tout de suite.

## Thème

**Affichage > Thème** : comme Windows, clair ou sombre ; le bouton soleil / lune bascule entre les deux. La couleur
d'accent est celle de Windows.

## Langue

**Affichage > Langue** : comme Windows (français si Windows est en français, sinon anglais), Français ou English.
La nouvelle langue est utilisée au prochain démarrage.
