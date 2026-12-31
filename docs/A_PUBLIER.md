# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand chrypox le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.35.0** (30/12/2026, version normale, signée : pixane-maj.json + .sig ; wiki à jour).
Les installateurs gardent le numéro 0.35.0 jusqu'à la prochaine publication ; une version publiée se corrige avec le numéro suivant.

## Nouveautés

- **Modifier dans Pixane Motion** : clic droit sur un clip vidéo ; il s'ouvre dans Pixane Motion, puis revient à la même place dans le
  montage. Vidéo d'origine jamais modifiée, son et effets gardés, « Revenir au clip d'origine » à tout moment. Tutoriel 59.

- **PROPRIÉTÉS en cartes** : les réglages d'un clip sont rangés par sujet (Position et taille, Couleurs, Étalonnage, Effets, Détourage
  et masque, Volume, Vitesse, Fondus…), une seule carte ouverte à la fois, un point de couleur là où quelque chose a été réglé, un
  champ « Chercher un réglage… ». Chaque effet ajouté a sa ligne : œil, croix, poignée pour changer l'ordre. Un titre ajouté ouvre sa carte. Même présentation que Pixane
  Motion.

## Optimisations

## Corrections

- **Enlever un élément qui bouge** : la finition par l'IA vidéo pouvait laisser une tache de couleur unie (un objet redessiné dans une partie
  seulement de la zone, que le contrôle ne voyait pas). Elle est maintenant repérée et refusée : le premier effacement, propre, est gardé.
- **PROPRIÉTÉS : chaque nombre a son nom** (Horizontal, Vertical, Largeur, Hauteur, À gauche, À droite, En haut, En bas) au lieu de X, Y, L, H, G, D, B.
- **Cases à cocher et grilles de position** : bien visibles sur le fond des cartes, même vides, en thème sombre et en thème clair.
- **Photos JPEG toutes blanches** : une photo JPEG posée sur la ligne de temps s'affichait et s'exportait en blanc (les PNG, WebP et
  BMP n'avaient pas ce défaut). Corrigé, avec un essai automatique sur chaque format.

- **Icône à la bonne taille** : dans la barre des tâches et les raccourcis, elle est aussi grande que celles de Pixane Photo et des autres programmes.

- Clip coupé après une image clé (zoom, position, couleurs…) : le morceau de droite pouvait garder une valeur un peu fausse sur ses
  dernières images. Il reste maintenant exactement comme avant la coupe.
