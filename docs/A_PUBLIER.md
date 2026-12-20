# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.29.0** (19/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.29.0 jusqu'à la prochaine publication.

## Nouveautés

- Tutoriels 44 (lier et fusionner des clips) et 45 (faire le montage avec un assistant IA), déjà sur GitHub.

- Aperçu calculé bien plus vite après l'ajout d'un titre dans un montage 4K : copie allégée transparente faite en quelques
  secondes, deux passages calculés à la fois si le PC le permet, départ plus tôt après une modification.
- MÉDIAS : « Retirer les médias non utilisés » (clic droit).
- **Ajouter une police…** (Fichier, et bouton + de l'éditeur de titre) : .ttf, .otf, .ttc ou directement le .zip téléchargé.
- Fichier > Exporter vers un autre logiciel (XML) : le montage en Final Cut Pro XML, pour Adobe Premiere Pro, DaVinci Resolve… ;
  titres et effets calculés à part (ProRes, WAV).
- Import d'un montage XML : la musique stéréo n'est plus posée deux fois, et l'image juste après un fondu est la bonne.
- Les fichiers d'une exportation en attente ou en cours sont protégés : Windows refuse de les effacer avant la fin.
- File d'exportation : elle ne part plus toute seule, la première exportation attend le bouton **Démarrer** ; ensuite elles
  s'enchaînent. Pause ou arrêt pendant le calcul : Pixane Video propose de finir d'abord le fichier en cours.
- EXPORTATIONS : bouton **Refaire** sur une exportation finie, en échec ou annulée (même montage, mêmes réglages).
- Assistant IA : l'outil « export » ajoute à la file sans la lancer, sauf si on lui demande de démarrer (start).

## Corrections

- « Fichier ouvert dans Pixane Video » alors qu'il avait été retiré : un fichier enlevé du montage (ou d'un projet fermé) est
  maintenant libéré aussitôt ; Ctrl+Z le rouvre.
- Voile gris (« brouillard ») pendant la lecture quand l'aperçu calculé servait : le noir redevient noir. Les exportations
  n'étaient pas touchées. Même correction pour les copies allégées des PC sans carte NVIDIA.
- Titres de Pixane Motion nets dans tous les formats de montage (4K, 4K cinéma, 2K, vertical 4K, taille libre) : ils sont
  calculés à la taille du montage au lieu d'être agrandis, et recalculés si le montage change de taille. Dans un montage 4K
  déjà fait : clic droit sur le titre dans MÉDIAS > Mettre à jour depuis Pixane Motion.
- Qualité de lecture « Pleine » : l'image n'est plus floue pendant la lecture (l'aperçu calculé et les copies allégées étaient
  plus petits que le choix). Nouveau choix « Automatique » (réglage de base) : allégé et fluide, comme avant.
- Couleurs un peu ternes pendant la lecture de l'aperçu calculé (l'orange surtout) : maintenant les mêmes qu'à l'arrêt.
- Rectangle noir autour d'un titre transparent pendant la lecture (Automatique, 1/4, 1/8, 1/16) dans un montage plus haut que
  1080 lignes : la copie allégée du titre perdait la transparence. Les exportations n'étaient pas touchées.
- Logo à l'exportation parfois remplacé par un rectangle blanc, sur toute la vidéo ou quelques images (au hasard) : le logo
  est maintenant lu avant le début des calculs.
- Plantage rare à la fermeture, si un passage de l'aperçu finissait de se calculer à cet instant (rien n'était perdu).

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [x] **Traductions** (faites avec la 0.26.0) : Issue épinglée « Help translate Pixane
      Video into your language » (étiquettes help wanted et translation), lien dans les notes de la version, sujet
      « translation » sur le dépôt ; ligne dans la feuille de route. Weblate / Crowdin : gratuits seulement pour les
      licences « open source » au sens strict (pas la Licence Pixane) : ne pas compter dessus.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
