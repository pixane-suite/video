# 44. Lier et fusionner des clips

**But :** faire bouger plusieurs clips ensemble, ou en faire un seul élément.

**Il faut :** plusieurs clips sur la ligne de temps. **Durée :** environ 5 minutes.

## Lier ou fusionner ?

- **Lier** : les clips restent séparés, mais se déplacent, se coupent et se suppriment ensemble. Ils peuvent être sur des
  pistes différentes (une vidéo et une musique, par exemple).
- **Fusionner** : les clips d'une même piste deviennent **un seul élément**, qui reçoit fondus, transitions et effets d'un
  bloc. Rien n'est recalculé ni perdu.

## Étape 1 : choisir les clips

- **Ctrl + clic** sur chaque clip, l'un après l'autre.
- Pour toute une piste : **clic droit** sur la piste, puis **Choisir tous les clips de la piste**.

Les clips choisis sont entourés.

## Étape 2 : lier

- **Clic droit** sur l'un des clips choisis, puis **Lier les clips choisis** (ou **Ctrl + Maj + L**).
- **Ctrl + L** les délie.

![Les clips choisis et le menu du clic droit](images/44-1.webp)

## Étape 3 : fusionner

- Choisir les clips d'une piste, puis **Fusionner les clips choisis** (**Ctrl + G**), dans ce même menu.
- Plus rapide pour une piste entière : **Fusionner tous les clips de la piste**, en bas du menu.

![Les trois clips sont devenus un seul élément](images/44-2.webp)

L'élément (**1**) se déplace, se coupe et se rogne comme un clip ordinaire. Dans **PROPRIÉTÉS**, un réglage s'applique à
tout ce qu'il contient. Le son lié est fusionné en même temps, sur sa piste.

## Étape 4 : revenir en arrière

- Choisir l'élément, puis **Défusionner** (**Ctrl + Maj + G**) : les clips d'origine reviennent avec leurs réglages.

![Les clips d'origine sont revenus](images/44-3.webp)

Les effets posés sur l'élément entier sont retirés ; ceux de chaque clip sont gardés.

## Si ça ne marche pas

- **Rien ne se passe** : la piste est peut-être verrouillée (cadenas) ; un message le dit en bas de la fenêtre.
- **La vitesse ou l'image figée ne sont plus proposées** : elles se règlent sur les clips d'origine, avant de fusionner.
- **Le projet doit s'ouvrir sur un autre ordinateur** : il y faut Pixane Video 0.29.0 ou plus récent.

---

*Vidéos : Los Muertos Crew, Efrem Efre et Serg Alesenko, sur [Pexels](https://www.pexels.com).*
