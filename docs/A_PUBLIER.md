# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.27.2** (17/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Installateur 0.28.0 préparé le 17/12/2026, **pas encore publié** (accord et signature de Christophe à demander).

## Nouveautés

- Pastilles **Moteur IA** et **Assistant IA** colorées en entier : grise (non connecté / en veille), orange qui
  clignote (démarrage, connexion), verte (prêt / connecté), rouge (problème). L'assistant repasse au gris quand on le ferme.
- **Occupation du PC** au milieu de la barre du bas : jauges en couleur CPU, GPU, VRAM, RAM (Affichage > Afficher
  l'occupation du PC) ; moins de 1 % d'un cœur.
- **Artiste, titre et année** écrits dans la vidéo exportée (proposés d'après le fichier d'origine), ou dans une copie
  d'une vidéo déjà faite, sans refaire l'image ni le son (Fichier > Artiste, titre et année d'une vidéo…).
- **Enlever un titre (IA)** : un titre de couleur posé sur un plan presque immobile est découpé à la lettre, avec son
  ombre et ses éclaboussures ; les visages et les objets derrière ne sont plus refaits inutilement.
  Si le titre apparaît ou disparaît pendant le plan, le vrai décor est repris dans l'image où il n'est pas là, même
  quand la lumière change. Sur un fond uni ou flou, le dégradé et le grain de l'image sont prolongés.

## Corrections

- **Fenêtre figée à l'arrêt de la lecture** quand la sortie son disparaissait (casque débranché, écran éteint) : l'arrêt
  ne bloque plus, la lecture continue et le son reprend tout seul sur la sortie en cours. Sans aucune sortie son, les
  images se lisent quand même.
- Enlever un texte (IA) : le calcul ne plante plus quand un titre reste affiché longtemps.
- Enlever un texte (IA) : la partie refaite a exactement les couleurs de la vidéo (elle tirait un peu sur le violet dans
  les roses et les rouges en HD et en 4K). Pour un texte déjà enlevé, refaire le calcul.
- Enlever un texte (IA) : dans les flashs et les plans de quelques images, le titre est aussi découpé à la lettre.
- Capture d'écran : couleurs vives enregistrées justes.
- Sauvegarde automatique juste après l'ajout d'un projet Pixane Motion.
- Pastilles : texte lisible sur l'orange du thème sombre ; jauges jamais coupées dans une fenêtre étroite.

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
