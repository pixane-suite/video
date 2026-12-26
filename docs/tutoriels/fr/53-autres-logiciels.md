# 53. Travailler avec d'autres logiciels

**But :** continuer un montage dans un autre logiciel, et savoir quels fichiers Pixane Video accepte.

**Il faut :** un montage. **Durée :** environ 5 minutes.

## Étape 1 : envoyer le montage

- **Fichier > Exporter vers un autre logiciel (XML)…** (**1**), puis choisir où enregistrer le fichier.

![Le menu Fichier](images/53-1.webp)

- S'il y a des titres, des effets ou des ralentis, une question apparaît :
  - **Calculer** en fait des vidéos, dans un dossier à côté du fichier XML : l'image reste juste, mais le texte n'est plus
    modifiable ;
  - **Sans ces éléments** les laisse de côté.
- Dans l'autre logiciel, importer le fichier **.xml** : Premiere Pro (**Fichier > Importer**) ou DaVinci Resolve
  (**File > Import > Timeline**).

Restent modifiables : les coupes, les pistes, les fondus, la taille et la place de l'image, le volume et les marqueurs.

> Le fichier XML **cite** vos vidéos, il ne les contient pas : les laisser à la même place.

## Étape 2 : recevoir un montage

- Dans l'autre logiciel, exporter en **Final Cut Pro XML** ou en **EDL**.
- Dans Pixane Video : **Fichier > Importer un montage (Premiere : XML, EDL)…** (**2**). Le tutoriel 28 donne le détail.

## Étape 3 : les autres fichiers

| Fichier | Dans Pixane Video |
|---|---|
| Vidéo, son ou image, avec ou sans transparence | oui |
| Image Photoshop (.psd) | oui, en une seule image |
| Animation Lottie (.json), LUT (.cube), sous-titres (.srt) | oui |
| Effets OpenFX, plugins audio VST3 et CLAP | la plupart |
| Projets .prproj, .aep, modèles .mogrt, plugins .aex | non |

Quand un fichier ne marche pas, un message dit pourquoi et quoi faire à la place.

![Le message pour un projet After Effects](images/53-2.webp)

La liste complète est dans **Aide > Guide de Pixane Video**, « Fichiers d'autres logiciels ».

## Si ça ne marche pas

- **L'autre logiciel ne trouve pas les vidéos** : elles ont changé de place, ou de nom.
- **Une vidéo .mkv ou .webm est refusée** ailleurs : la convertir d'abord en MP4 ou en MOV.
- **Avant d'acheter un effet ou un modèle** : chercher **OpenFX**, **LUT .cube**, **Lottie** ou **vidéo** dans sa
  compatibilité.

---

*Vidéos : Los Muertos Crew, Efrem Efre et Serg Alesenko, sur [Pexels](https://www.pexels.com). Adobe, After Effects,
Photoshop et Premiere Pro sont des marques d'Adobe ; DaVinci Resolve est une marque de Blackmagic Design.*
