# 28. Exporter, et reprendre un montage Premiere

**But :** fabriquer la vidéo finale, et savoir reprendre un montage commencé dans Adobe Premiere Pro.

**Il faut :** un montage. **Durée :** environ 10 minutes.

## Étape 1 : régler l'exportation

- **Fichier > Exporter…** (**Ctrl+M**) ou le bouton **Exporter…**
- Choisir un **préréglage** (**1**) : il remplit tous les réglages. Par exemple **YouTube**, **Instagram / TikTok**
  (en hauteur), **Famille** (fichier léger) ou **Son seul**.
- Donner un **Nom du fichier** (**2**) et choisir le **Dossier** (**3**).
- **Artiste**, **Titre** et **Année** sont écrits dans la vidéo : VLC et l'Explorateur les affichent. Vide : pas écrit.
  (Pour une vidéo déjà faite : **Fichier > Artiste, titre et année d'une vidéo…**)
- En bas, le **résumé** donne le fichier produit et une estimation de sa taille.
- Un **trait orange** signale un oubli possible : aucun son, piste coupée ou masquée, vidéo sans son. Rien n'est bloqué.
- Cliquer sur **Ajouter à la file d'exportation** (**4**), puis sur **Démarrer** dans le panneau **EXPORTATIONS**.

![La fenêtre d'exportation](images/28-1.webp)

Les réglages de droite sont tous modifiables. **Enregistrer…** les garde comme préréglage à vous. Dans la partie
**SON**, **Volume final** (-14 LUFS conseillé) donne à toutes vos vidéos le même volume, sans saturer (tutoriel 21).

## Étape 2 : suivre l'exportation

- Le panneau **EXPORTATIONS** (**1**) montre l'avancement et le temps restant. On peut continuer à monter.
- On peut ajouter plusieurs exports : ils passent l'un après l'autre (tutoriel 48). Pour un fichier léger : tutoriel 49.
- Le bouton **dossier** montre le fichier fini ; le **carré** arrête l'exportation, la
  **croix** retire la ligne.
- Un oubli dans le montage ? Bouton **réglages** de la ligne, puis **Modifier le montage sur la ligne de temps…** : corrigez,
  puis **Mettre à jour l'exportation**. Votre montage en cours revient ensuite tel quel.

![L'exportation terminée](images/28-2.webp)

## Étape 3 : reprendre un montage Premiere

- Dans Premiere : **Fichier > Exporter > Final Cut Pro XML** (le plus complet) ou **Fichier > Exporter > EDL**.
- Dans Pixane Video : **Fichier > Importer un montage (Premiere : XML, EDL)…** (**1**) et choisir ce fichier.

![Le menu Fichier](images/28-3.webp)

- Les clips sont posés aux mêmes places, sur les mêmes pistes, avec leurs fondus enchaînés. **Ctrl+Z** retire tout
  l'import d'un coup.
- **Ne sont pas repris** : les effets, les titres, les changements de vitesse, ni le fichier de projet .prproj.

## Si ça ne marche pas

- **Des fichiers sont introuvables à l'import** : les placer à côté du fichier XML ou EDL, ou les importer d'abord
  dans **MÉDIAS**.
- **Des bandes noires dans la vidéo** : le préréglage n'a pas la même forme que le montage (par exemple un montage en
  largeur exporté en vertical).
- **Le fichier est trop gros** : choisir **Famille (fichier léger)**, ou baisser la **Qualité**.

---

*Vidéo : Los Muertos Crew, sur [Pexels](https://www.pexels.com). Adobe et Premiere Pro sont des marques d'Adobe.*
