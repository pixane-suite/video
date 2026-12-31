# 33. Fond vert et masque

**But :** enlever un fond vert (une personne ou un logo filmé devant un fond uni) pour la poser sur une autre vidéo, et
ne garder qu'une partie d'une image avec un masque.

**Il faut :** un clip filmé sur fond vert (ou d'une autre couleur unie) sur V2, au-dessus du nouveau fond sur V1.
**Durée :** environ 10 minutes.

## Étape 1 : enlever le fond vert

- Choisir le clip sur fond vert (**1**), sur la piste **au-dessus** du nouveau fond.
- **PROPRIÉTÉS**, carte **Détourage et masque** : cocher **Enlever le fond vert (ou d'une autre couleur)** (**2**). La couleur du
  fond est cherchée toute seule ; **Trouver** (**3**) la cherche à nouveau sous la tête de lecture, et un clic sur la
  couleur permet de la choisir.
- **Tolérance** : à monter si des morceaux du fond restent, à baisser si la personne devient transparente.
- **Douceur des bords** : passage doux autour de la personne (cheveux). **Retirer le reflet** : enlève la teinte verte
  renvoyée sur les bords et la peau.

![Le fond vert enlevé](images/33-1.webp)

## Étape 2 : un masque

- Choisir le clip du dessus (**1**), puis **Masque** (**2**) : **Rectangle** ou **Ellipse**. Seul l'intérieur de la forme
  est gardé ; on voit la piste du dessous autour.
- **Centre** et **Taille** en % de l'image ; **Bord doux** pour fondre le bord.
- **Inverser (garder l'extérieur)** (**3**) : cache l'intérieur à la place (par exemple pour masquer un élément).

![Un masque en ellipse](images/33-2.webp)

Idées : un rond autour d'un visage ; la même personne deux fois dans l'image (deux clips filmés au même endroit, l'un
masqué à moitié sur la piste du dessus). Les réglages ont un losange ◇ : avec des images clés, le masque peut suivre
un mouvement (tutoriel 30).

## Si ça ne marche pas

- **On voit du noir autour** : il n'y a rien sur la piste du dessous à cet endroit.
- **Des taches du fond restent** : monter la **Tolérance**, ou cliquer sur **Trouver** sur une image où le fond est bien
  visible. Un fond mal éclairé (ombres, plis) se retire moins bien.
- **Tout enlever** : **Retirer le fond vert et le masque**.

---

*Vidéos : Los Muertos Crew, Corentin Jacquemaire et Efrem Efre, sur [Pexels](https://www.pexels.com) ; le clip du
logo sur fond vert a été fabriqué pour ce tutoriel.*
