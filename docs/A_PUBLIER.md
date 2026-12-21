# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.32.0** (21/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.32.0 jusqu'à la prochaine publication.

## Nouveautés

- **Assistant IA : 7 outils de plus et des réglages en plus** (32 outils). Recadrage, Ken Burns, glitch, fond vert,
  masque, LUT, détourage de la personne, mode de fusion et cadrage d'un clip ; masquer / couper / supprimer une piste ;
  désactiver un clip ; format du montage ; enregistrer le projet ; voix ou musique seule (IA) ; agrandir ou ralentir un
  clip (IA) ; fenêtres de plus : Enlever un élément, Égaliser le volume, musique sous la voix, format avec recadrage
  automatique, multicaméra, rythme, visualiseur, voix off, capture, réglages du montage.
- **Assistant IA : il enlève lui-même un texte ou un élément** (34 outils) avec le moteur de Pixane Video, sans
  fenêtre : zones ou texte trouvé seul, début / fin, élément suivi ; avancement (ai_removal_status) puis vérification.
  Règle de travail : les outils de Pixane Video d'abord ; s'ils ne suffisent pas, ses propres moyens, résultat remis
  comme nouveau fichier (annulable).

## Corrections

- **Assistant IA** : une demande envoyée pendant qu'une autre travaille reçoit tout de suite « Pixane Video est occupé
  par… » au lieu de rester bloquée derrière (relais pixane-mcp à plusieurs connexions).

- **Assistant IA** : une action longue n'est plus abandonnée après 10 minutes (1 heure maintenant).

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
