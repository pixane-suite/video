# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.22.1** (11/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.22.1 jusqu'à la prochaine publication.

## Nouveautés

- **Regarder le montage pendant un calcul** : zoom et déplacement dans l'aperçu et la ligne de temps.
- **Réduire / agrandir / fermer** sur les fenêtres de travail.
- **Puissance de l'IA** (Préférences) : minimum, normal ou maximum, au choix, avec avertissement ; commune avec Pixane
  Photo, change tout de suite.
- **Bandeau artiste et titre** : trois nouveaux styles (Pixels, Vinyle, Onde sonore), aperçu animé ; ils remplacent l'ancien style
  « Barres » (les anciens projets s'ouvrent en « Pixels », textes et logo gardés). Taille du titre (avec l'année) et de
  l'artiste réglables séparément ; de même pour les deux textes de tous les modèles de titres.
- **Titres de Pixane Motion** : fenêtre de réglage avec aperçu animé, logo, police, couleurs et tailles ; artiste, titre et
  année lus dans le nom de la vidéo ; options gardées ; modifiables d'un double-clic sur la ligne de temps ou dans
  PROPRIÉTÉS ; ajouter, copier (un seul fichier) ou enlever un modèle ; recalculés à l'ouverture d'un projet s'ils manquent.
  L'aperçu s'arrête dès que le titre est ajouté (calcul plus rapide) ; après une mise à jour de Pixane Motion, un titre
  ajouté est recalculé.
- **Logo d'exemple** (Pixane Photo) dans tous les modèles de titres avec un logo.

## Corrections

- Pixane Motion installé à deux endroits (pour soi et pour tous) : Pixane Video se sert du plus récent.
- Plantage possible à la fermeture pendant le calcul des copies allégées.
- Préférences : la page défile sur un petit écran au lieu de dépasser.

- Fin d'un calcul IA : le moteur commun n'est plus vidé pendant un calcul de Pixane Photo (ses modèles lui resservent).

- **Moteur IA commun avec Pixane Photo** : avant un gros calcul (Flux, IA vidéo), Pixane Video attend que le moteur ait
  fini le travail de Photo, puis vérifie la mémoire libre (moteur vidé et courte pause si elle manque).

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
