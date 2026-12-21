# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.31.1** (20/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.31.1 jusqu'à la prochaine publication.

## Nouveautés

- **Exporter** : la fenêtre signale un montage sans aucun son, les pistes son coupées, les pistes image masquées et les
  vidéos sans son (rien n'est bloqué) ; l'assistant IA reçoit les mêmes avertissements.
- **Modifier le montage d'une exportation de la file sur la ligne de temps** (même sans projet enregistré) : le montage en
  cours est mis de côté puis rendu tel quel ; « Mettre à jour l'exportation » ou « Abandonner les changements ».
- **Exportations finies gardées dans la liste après la fermeture** (Préférences > Montage, nombre de jours au choix,
  30 de base) : Refaire ou Modifier le montage restent possibles après une extinction de l'ordinateur.
- **Ménage automatique du dossier de travail** (Préférences > Dossiers) : fichiers refaits automatiquement qui n'ont pas
  servi depuis X jours effacés au démarrage ; taille maximale de l'aperçu calculé au choix. Montage ouvert et calculs de
  l'IA jamais touchés.
- **Exporter : « Qualité constante, débit maximal »** : la qualité du curseur sans jamais dépasser le débit donné
  (fichiers plus légers) ; « Débit fixe » s'appelle maintenant « Débit moyen » (c'en était déjà un).
- **Lancer la liste d'exportation ?** Quand une exportation est ajoutée à une file à l'arrêt, une question propose de
  la démarrer tout de suite (choix retenu au besoin, réglable dans Préférences > Montage).
- **Exporter : « Compression » Rapide / Meilleure / Maximale** : 2 passes en VP9 et AV1 (environ 28 % de place en moins à
  qualité égale, calcul 2 à 4 fois plus long), réglage le plus soigné de la carte NVIDIA. AV1 : réglage de base plus soigné
  (preset 6 au lieu de 8 : image nettement plus belle, même temps à 10 % près). MLT corrigé pour les 2 passes (`getcwd`).

## Corrections

- « Son d'origine recopié » : un morceau désactivé n'est plus entendu dans la vidéo exportée.
- « Modifier… » une exportation de la file : taille, cadence et son recopié pris dans le montage de cette exportation, et
  non dans le montage ouvert à ce moment-là (une exportation « taille du montage » pouvait changer de taille).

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
