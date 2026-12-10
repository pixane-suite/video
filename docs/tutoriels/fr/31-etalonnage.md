# 31. L'étalonnage des couleurs

**But :** donner une ambiance à une vidéo : ombres bleutées, lumières chaudes, plus de contraste, ou un « look » tout fait
(LUT).

**Il faut :** une vidéo ou une photo sur la ligne de temps. **Durée :** environ 10 minutes.

## Étape 1 : teinter les ombres et les lumières

- Choisir le clip, puis descendre dans **PROPRIÉTÉS** jusqu'à **ÉTALONNAGE**.
- Trois roues : **Ombres**, **Tons moyens**, **Lumières**. Tirer le petit rond vers une couleur teinte cette partie de
  l'image : ici les ombres vers le bleu (**1**) et les lumières vers l'orange (**2**).
- Le curseur sous chaque roue rend cette partie plus sombre ou plus claire. **Double clic** sur une roue : retour au
  centre.

## Étape 2 : la courbe

- **Courbe** (**3**) : **Luminance**, **Rouge**, **Vert** ou **Bleu**. Cliquer ajoute un point ; on le tire. Une courbe en
  « S » (bas un peu plus bas, haut un peu plus haut) donne plus de contraste.
- Clic droit ou double clic sur un point : il est enlevé. **Remettre droite** annule le canal choisi.

![Roues et courbe](images/31-1.webp)

## Étape 3 : une LUT (facultatif)

- **LUT (.cube)…** (**4**) : une table de couleurs toute faite, par exemple un « look » de film ou la conversion d'une
  vidéo filmée en profil plat (log). **Force de la LUT** : de 0 à 100 %.
- Les LUT des **packs Pixane** installés sont proposées directement.

## Pour aller plus loin

- **Balance des blancs automatique** (dans EFFETS) : remet les gris en gris quand l'image est trop jaune ou trop bleue.
- **Affichage > Histogramme et vectorscope** : mesure l'image de l'aperçu (noirs à gauche, blancs à droite ; couleurs
  plus vives loin du centre ; trait en pointillé = tons de peau).

## Si ça ne marche pas

- **Tout remettre à zéro** : **Retirer l'étalonnage** (roues, courbes et LUT).
- **« Ce fichier n'est pas une LUT 3D .cube lisible »** : seules les LUT 3D au format .cube sont lues.
- **L'aperçu saccade** : l'étalonnage se calcule à chaque image ; baisser la qualité de l'aperçu (« Pleine » → « 1/2 »).

---

*Vidéo : Corentin Jacquemaire, sur [Pexels](https://www.pexels.com).*
