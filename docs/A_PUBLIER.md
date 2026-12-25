# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.32.0** (21/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.32.0 jusqu'à la prochaine publication.

## Nouveautés

- **Fichiers posés directement sur la ligne de temps** depuis l'Explorateur de Windows (un ou plusieurs, à la suite), sans passer par MÉDIAS.
- README, guide, À propos : l'IA travaille sur l'ordinateur, pas en ligne ; plus lent qu'un service payant, mais gratuit et privé.
- **HDR10 et HLG (première partie, branche hdr10)** : un montage de vidéos HDR s'exporte en vrai HDR 10 bits (H.265 ou
  AV1), lumière de référence gardée, fichier relu à la fin (« HDR10 vérifié ») ; pastille HDR10 / HLG / 10 bits dans
  MÉDIAS, question à la première vidéo HDR posée, ligne « Lumière et couleurs » dans Exporter. Titres,
  bandeaux, photos et vidéos normales posés sur du HDR sont convertis (blanc à 203 nits), avec effets, fondus et
  transparence. Effets, réglages, fondus, transitions, modes de fusion, images figées, éléments fusionnés et logo
  sont calculés en HDR aussi. Texte ou élément enlevé (IA) et plugins OpenFX compris ;
  HDR10 et HLG mélangés sortent en HDR10. Préréglages « YouTube HDR » et « Télé HDR ». Tutoriel 46.
- **Convertir en HDR…** (clic droit sur un clip) : reflets, lampes et ciel plus lumineux dans un fichier HDR10, trois
  intensités (400, 600, 1000 nits), un clip, plusieurs ou tout le montage. Lumières étendues, pas du vrai HDR filmé.
- **Vidéo HDR en couleurs normales** : aperçu, vignettes, copies allégées et exportation normale ne sont plus ternes ; les
  lumières fortes sont resserrées en douceur. L'IA (enlever un texte, agrandir, détourer, recadrer) lit les vidéos HDR
  pareil. Le fichier normal est marqué BT.709 (il gardait la marque BT.2020 de la source).
- **Exporter : piste masquée redemandée** : au clic sur « Ajouter à la file d'exportation », une question signale une
  piste image cachée qui contient quelque chose (« Exporter quand même » ou « Revenir »).

- **Assistant IA : 7 outils de plus et des réglages en plus** (32 outils). Recadrage, Ken Burns, glitch, fond vert,
  masque, LUT, détourage de la personne, mode de fusion et cadrage d'un clip ; masquer / couper / supprimer une piste ;
  désactiver un clip ; format du montage ; enregistrer le projet ; voix ou musique seule (IA) ; agrandir ou ralentir un
  clip (IA) ; fenêtres de plus : Enlever un élément, Égaliser le volume, musique sous la voix, format avec recadrage
  automatique, multicaméra, rythme, visualiseur, voix off, capture, réglages du montage.
- **Assistant IA : il enlève lui-même un texte ou un élément** (34 outils) avec le moteur de Pixane Video, sans
  fenêtre : zones ou texte trouvé seul, début / fin, élément suivi ; avancement (ai_removal_status) puis vérification.
  Règle de travail : les outils de Pixane Video d'abord ; s'ils ne suffisent pas, ses propres moyens, résultat remis
  comme nouveau fichier (annulable).

- **Enlever un texte (IA) : contrôle automatique** à la fin du calcul, sur chaque image : trace restée (part du texte
  encore visible), texte encore visible juste avant ou après la partie (fondu pas couvert), contour immobile. Une
  fenêtre le signale avec les temps (« Voir l'endroit ») ; l'assistant IA le reçoit dans ai_removal_status.

- **Enlever un texte (IA) : grain vivant** : une zone refaite figée sur une vidéo qui scintille (grain, pellicule)
  reçoit le grain de la même image pris juste à côté (mesuré sur House On A Hill : la zone vivait 3 fois moins que le
  décor, maintenant presque autant).

- **Enlever un texte (IA) : ombre portée douce et vrai décor pris plus loin** : l'ombre grise d'un titre sur un fond
  clair est reconnue ; le décor visible plus tard dans le plan est cherché jusqu'à 3 s plus loin et recalé directement
  (Loïc Nottet, Mr/Mme : vraies fenêtres au lieu de fenêtres inventées).

- README et guide : « Pour qui ? » complété (Pixane Video ne prétend pas remplacer les grands logiciels, il rend le montage accessible), comme dans À propos.

## Corrections

- Fichiers glissés dans Pixane Video avec Maj enfoncée : toujours copiés, jamais déplacés (l'Explorateur pouvait effacer l'original).
- **Image en trop à la fin d'une vidéo** : la longueur donnée par MLT comptait souvent une image de plus que le
  fichier (vérifié sur 7 clips) ; sur cette image, un texte effacé pouvait revenir un instant. Pixane Video compte
  maintenant les vraies images (lues à la fin du fichier), aussi dans les projets déjà enregistrés.

- **Assistant IA** : une demande envoyée pendant qu'une autre travaille reçoit tout de suite « Pixane Video est occupé
  par… » au lieu de rester bloquée derrière (relais pixane-mcp à plusieurs connexions).

- **Assistant IA** : une action longue n'est plus abandonnée après 10 minutes (1 heure maintenant).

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
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
