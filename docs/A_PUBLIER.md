# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand chrypox le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.33.0** (25/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig ; wiki en ligne).
Les installateurs gardent le numéro 0.33.0 jusqu'à la prochaine publication.

## Nouveautés

- **Enlever un texte : Chercher dans tout le clip** : liste des textes avec leur image, leur début et leur fin ; ceux qui sont
  cochés sont enlevés en une fois.
- **Avant / après…** d'un texte ou d'un élément enlevé : les deux images côte à côte, zoom, « Éclaircir ».
- **Plus tard / Démarrer** pour les effacements : tout préparer le jour, calculer la nuit ; l'ordinateur ne se met plus en veille
  pendant un effacement ou une exportation.
- **Exportation en 10 bits sans HDR** (case, H.265 et AV1) : garde les dégradés fins d'une vidéo 10 bits.
- **Temps de calcul annoncé avant l'exportation**, appris des exportations précédentes.
- Assistant IA : open_project (refusé si le projet ouvert n'est pas enregistré), read_timeline dit s'il reste des changements à
  enregistrer, view_frame montre une zone à 100 % calculée avec les fichiers d'origine.

## Optimisations

- **VP9 « Meilleure » (2 passes) environ 2,4 fois plus rapide** en 4K, même image et même poids.

## Corrections

- **ProRes** : une vidéo 10 bits sans effet garde vraiment ses 10 bits (elle passait par du 8 bits).
- **Vidéo HDR montrée ou exportée en normal** : les couleurs très vives gardent leur teinte (une flamme orange ne devient plus rose).
- **Éclair à la fin d'un clip** : une vidéo plus lente que le montage (25 i/s dans du 29,97 ou du 60, ralenti) pouvait montrer un
  instant l'image d'après la coupe, donc le plan suivant. Aperçu et exportation.
- Assistant IA : son « undo » ne défait que ses propres changements, jamais ceux de l'utilisateur ; « Tout refuser » ne remet plus le
  montage d'un autre projet après un changement de projet.
- Guide FR / EN (wiki déjà à jour) : modèles de l'IA et réglages d'exportation des Préférences, Vider la liste des projets récents ; titre anglais « Search what is said ».
## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] README (« Ce que Pixane Video sait faire ») à jour ; wiki : `python outils/wiki.py <dossier du wiki>` puis envoi (guide, tutoriels, docs/questions.*.md).
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [x] **Traductions** (faites avec la 0.26.0) : Issue épinglée « Help translate Pixane
      Video into your language » (étiquettes help wanted et translation), lien dans les notes de la version, sujet
      « translation » sur le dépôt ; ligne dans la feuille de route. Weblate / Crowdin : gratuits seulement pour les
      licences « open source » au sens strict (pas la Licence Pixane) : ne pas compter dessus.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Optimisations » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
