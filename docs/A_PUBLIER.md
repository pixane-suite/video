# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.26.0** (16/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.26.0 jusqu'à la prochaine publication.

## Nouveautés

- Assistant IA : boutons **Brancher à Claude Code** et **Brancher à Claude Desktop** (Préférences > IA) : Pixane Video
  s'inscrit lui-même, pour tous les dossiers (Claude Code), sans rien taper.
- **IA > Ouvrir Claude Code** : Claude Code s'ouvre dans un terminal, déjà branché à Pixane Video.
- Installateur : case « Brancher Pixane Video aux assistants IA installés sur ce PC » (cochée au départ).
- Enlever un texte / un élément : lien **Arrêter** à côté de l'avancement ; avertissement avant de traiter plus de 10 s.

## Corrections

- Enlever un texte : la fenêtre ne se fige plus pendant la lecture de l'image (repérage).

- Texte d'installation de l'assistant IA : la ligne pour Claude Code marche maintenant dans tous les dossiers (`-s user`),
  et dit de redémarrer l'assistant.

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
