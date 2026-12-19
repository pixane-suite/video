# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.28.0** (18/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Installateur 0.28.1 préparé le 19/12/2026, **pas encore publié** (accord et signature de Christophe à demander).

## Nouveautés

- **TRANSITIONS et EFFETS montrés sur de vraies photos** ; sous la souris, la vignette s'anime (la transition ou le
  fondu se joue, l'image se voit sans puis avec l'effet). Aussi dans la galerie des effets d'un clip.
- **Affichage > Vignettes avec mes images** : ces vignettes utilisent les clips du montage.
- **Exportation** : un message prévient quand la vidéo sera plus petite que le montage (4K vers 1080p) ou quand le débit fixe
  est trop bas pour la taille, avec un bouton pour corriger ; rien n'est bloqué.

## Corrections

- **Plantage de l'exportation (et de l'aperçu) avec une transition après une photo** (diaporama) : corrigé dans MLT.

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
