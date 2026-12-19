# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.28.1** (19/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Installateur 0.29.0 préparé le 19/12/2026, pas encore publié (signature et accord de Christophe à demander).

## Nouveautés

- **Fusionner** (Ctrl+G) : les clips choisis d'une piste, ou toute la piste, deviennent un seul élément, à déplacer, couper
  ou transformer d'un bloc, sans rien recalculer ni perdre ; **Défusionner** (Ctrl+Maj+G) remet les clips d'origine.
- Clic droit sur une piste : **Choisir tous les clips de la piste**.
- **Codex, Gemini CLI et LM Studio branchés en un clic** (Préférences > IA, et case de l'installateur), en plus de Claude Code et
  Claude Desktop ; README et guide : liste des assistants qui peuvent piloter le logiciel.

## Corrections

- **Lier les clips choisis** : tous les clips choisis sont bien liés (un clic droit sur l'un d'eux, ou un Ctrl + clic sur
  le bord d'un clip, en faisait sortir du choix). Les clips liés de tout le choix sont mis en évidence, et une piste verrouillée
  est signalée.

- Exportation : nom, artiste / titre / année et « Comme le fichier d'origine » sont pris sur la vidéo la plus présente dans le
  montage, plus sur un petit passage posé dessus.
- Un clip coupé en deux par un passage posé dessus : les deux morceaux ne sont plus liés entre eux.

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
