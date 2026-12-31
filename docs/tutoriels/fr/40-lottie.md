# 40. Animations Lottie

**But :** poser une animation Lottie (icône animée, bouton « abonne-toi », confettis, logo animé…) par-dessus une vidéo.

**Il faut :** un fichier Lottie (`.json` ou `.lottie`), par exemple trouvé sur LottieFiles ou fabriqué par Pixane Motion.
**Durée :** environ 5 minutes.

## Étape 1 : importer et poser l'animation

- Importer le fichier comme une vidéo (**1**) : il arrive dans MÉDIAS.
- Le poser sur une piste **au-dessus** du montage (**2**). Son fond est **transparent** : on voit la vidéo du dessous.
- Le clip dure une fois l'animation ; **rallongez-le** et elle se répète.

![L'animation posée sur la vidéo](images/40-1.webp)

L'animation est dessinée à la taille du montage, entière et centrée : elle reste nette à toutes les tailles.

## Étape 2 : la placer

- Choisir le clip, puis **PROPRIÉTÉS**, carte **Position et taille** : **Zoom** (**1**), **Position**, **Horizontal** (**2**) et **Vertical** (**3**), **Rotation**,
  comme pour une vidéo. Ici le bouton est réduit à 40 % et placé en haut à droite.
- Ou à la souris, dans l'aperçu (tutoriel 35).

![L'animation réduite et placée](images/40-2.webp)

## Si ça ne marche pas

- **Une partie de l'animation manque** : les formes, textes, masques, dégradés et tracés animés sont pris en charge ;
  certains effets propres à After Effects (flous, particules, 3D) ne le sont pas.
- **Le fichier n'est pas reconnu** : seuls les fichiers Lottie (exportés par Bodymovin, LottieFiles…) sont lus ; un
  autre fichier `.json` ne l'est pas.

---

*Vidéo : Los Muertos Crew, sur [Pexels](https://www.pexels.com) ; l'animation du bouton a été écrite pour ce tutoriel.*
