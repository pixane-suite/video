# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.18.0** (02/12/2026, pré-version « non finie », première sur pixane-suite/video).
Les installateurs gardent le numéro 0.18.0 jusqu'à la prochaine publication.

## Nouveautés

- Mises à jour signées : une nouvelle version ne s'installe toute seule que si elle porte la signature de l'auteur de la Suite Pixane (pixane-maj.json + .sig, vérifiés par Windows).
- Outils de la souris dans une barre au-dessus des pistes : sélection, rasoir, rogner et décaler la suite, déplacer une coupe, glisser le contenu, tout ce qui suit, texte (touches V, R, D, X, G, A, T).
- Pistes verrouillables (cadenas dans l'en-tête).
- PROPRIÉTÉS : chaque partie se replie d'un clic sur son titre (retenu).
- Ligne de temps : la roulette fait défiler à gauche / à droite ; Alt + roulette zoome ; Maj + roulette monte / descend.

- Exportation : « Volume final » (-14, -16 ou -23 LUFS, -14 par défaut) : le son mélangé est mesuré (EBU R128) puis réglé, chaque vidéo exportée a le même volume perçu, sans saturer.

- Menu du clic droit sur un clip, réorganisé et complété : couper (presse-papiers), retirer les effets, ouvrir le fichier d'origine, afficher dans l'Explorateur, montrer dans MÉDIAS, renommer, clip activé / désactivé, couleur du clip (8 couleurs), vitesse et durée, couper aux changements de plan, figer à partir d'ici, volume en dB, canaux (gauche seul, droite seul, mono).

## Corrections

- Recadrer à la souris : les poignées du milieu des bords recadrent toujours (sans le bouton Recadrer), l'image reste en place ; avant, glisser déplaçait toute l'image.

- Modèles de titres : « Arrivées et sorties » n'avait aucun effet sur un bandeau ou un modèle (il a ses propres arrivées : « Arrivées du texte ») ; la catégorie est maintenant cachée pour eux, comme « Arrivées du logo » et « Effets du logo » quand le titre n'a pas de logo.

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
