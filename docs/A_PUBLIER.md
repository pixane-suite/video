# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand chrypox le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.34.0** (26/12/2026, version normale depuis le 26/12/2026, signée : pixane-maj.json + .sig ; wiki à jour).
Les installateurs gardent le numéro 0.34.0 jusqu'à la prochaine publication.

## Nouveautés

- **Son : fin douce** (TRANSITIONS, 4e transition du son) : pour terminer une musique sans coupure. Options dans PROPRIÉTÉS : sans la voix à la
  fin (IA), compenser une chute de volume, résonance, silence final. Tutoriel 58. Assistant IA : set_fade choisit la forme et ces options.
- **Pistes de son d'un fichier** : étiquette dans MÉDIAS (« 5.1 + stéréo », « 2 sons »…), choix de la piste pour chaque clip (clic droit >
  Son, ou PROPRIÉTÉS), avertissement à l'exportation quand le fichier d'origine a d'autres pistes. Tutoriel 57.
- **Canaux d'un son 5.1 / 7.1** : développés sous le clip, une ligne par canal avec sa forme d'onde, son volume, couper et écouter seul ;
  ou séparés en six pistes, un clip par canal.
- **Ajouter un 5.1 à des vidéos finies** (menu Fichier) : une ou plusieurs vidéos, ou un dossier entier. Image, son d'origine, sous-titres,
  chapitres et pochette recopiés sans perte, puis vérifiés ; originaux jamais modifiés. Tutoriel 56.
- **Exportation : 5.1 créé à partir de la stéréo** (Son > Canaux) : voix au centre, ambiance à l'arrière, par calcul simple ou avec la voix séparée
  par l'IA ; force de l'arrière réglable. Le fichier garde aussi la **stéréo d'origine** dans une 2e piste ; piste par défaut au choix. Mélangé
  par un appareil stéréo, ce 5.1 redonne le son d'origine. Explications dans la fenêtre et dans le guide.
- **Dispositions des panneaux** (Affichage) : enregistrées sous un nom, remises d'un clic, disposition de départ. La place des panneaux est
  aussi gardée après un arrêt brutal ; un panneau resté sur un écran débranché revient. Tutoriel 55.
- **Fichier d'un autre logiciel** (.aep, .prproj, .mogrt, .xcf…) importé ou glissé : un message explique pourquoi il ne marche pas et quoi faire ;
  les autres fichiers sont importés normalement. Assistant IA : import_media donne la même explication.
- Guide et questions FR / EN : liste des fichiers d'autres logiciels (Adobe, GIMP, Krita, DaVinci Resolve…) qui marchent ou non.
- **8 tutoriels de plus** (47 à 54, FR / EN) : tous les textes d'un clip, file d'exportation, qualité et poids, agrandir ou ralentir,
  traduire et chercher, effets du son, autres logiciels, packs. En tout : 55 avec celui des dispositions.
- **Dossier de Claude Code** réglable (Préférences, IA), comme dans Pixane Photo ; au départ, le dossier des projets.

## Optimisations

- **Enlever un grand élément immobile** (monument, affiche) sur un plan à caméra fixe : décor inventé une seule fois puis posé sur tout le
  clip, stable et net ; ce qui passe devant reste. Dans le ciel, les traînées d'avion et les fils coupés sont prolongés. Automatique ; le reste (textes, petits éléments, éléments suivis) ne change pas, et ce qui
  est déjà calculé dans un projet est gardé.

## Corrections

- **Durée d'un titre de Pixane Motion** : les flèches avancent de 0,1 s (0,5 s possible sans taper le nombre).
- **Projet écrasé pendant l'ouverture d'un autre** : si l'assistant IA enregistrait pendant qu'un gros projet s'ouvrait, le nouveau montage
  allait dans l'ancien fichier. Rien ne s'enregistre plus pendant une ouverture, et le titre de la fenêtre annonce le projet qui s'ouvre.
- **Bandeaux et titres absents de la vidéo exportée** : si le dossier de travail avait été vidé après la mise en file, l'exportation se faisait
  sans eux, sans rien dire. Ils sont maintenant refaits avant le calcul ; s'il manque un fichier du montage, l'exportation s'arrête et dit lequel.
  « Vider le dossier de travail » garde ce dont la file a besoin.
- **Exportation** : un montage trop grand pour le format (H.264 : 4096 pixels sur la carte graphique) faisait planter le programme d'exportation ;
  un message dit maintenant quoi choisir.
- Assistant IA : ne modifie plus le montage pendant qu'une fenêtre de réglages est ouverte ; il est prévenu.
- Le panneau EFFETS, replié ou déplié, est retrouvé comme on l'avait laissé.
- **Effets du son** : le bouton **Ajouter un effet…** ne faisait rien sur un clip de son (ou visait le clip choisi avant), et les réglages
  d'un effet du son n'apparaissaient pas dans PROPRIÉTÉS.
- Fenêtre « Textes trouvés dans le clip » : la dernière ligne de l'aide était coupée.
- Guide : durée pendant laquelle une exportation finie peut être refaite.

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
- [ ] Installateur, push, release GitHub (version normale, comme Pixane Photo ; notes « ## Nouveautés » / « ## Optimisations » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
