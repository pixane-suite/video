# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.23.0** (13/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Prochain installateur : **0.24.0** (fabriqué le 15/12/2026, pas encore publié).

## Nouveautés

- **Aperçu et exportation plus rapides** avec des effets, surtout en 4K : zoom, Ken Burns, rotation, opacité, flou, netteté, vignette, titres et flous de mouvement partagés entre tous les cœurs du processeur (jusqu'à 1,9 fois plus rapide en lecture, flous de mouvement 4 à 6 fois) ; image inchangée.
- **Enlever un texte (IA) nettement mieux** : un titre immobile est enlevé lettre par lettre (ombre comprise), le vrai décor visible entre les lettres est gardé ; les fondus sont suivis à l'image près ; le décor caché est retrouvé jusqu'à 15 secondes plus loin ; lettres ornées prises en entier ; calcul plus court (la finition par l'IA vidéo est sautée là où elle n'apporte rien).

## Corrections

- Enlever un texte : une personne ou un objet sombre n'est plus pris pour du texte ; l'effacement ne déborde plus sur le plan suivant ; plus de grand rectangle flou ni de bout de titre oublié sur un fond presque blanc ; image qui ne saute plus quand la lumière change.
- Guide : arrivée du logo de « Nom et fonction » et « Réseaux sociaux » décrite correctement.

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
