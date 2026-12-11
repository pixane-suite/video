# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.21.1** (10/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.21.1 jusqu'à la prochaine publication.

## Nouveautés

- Tutoriels 29 « Modèles de titres », 30 « Images clés », 31 « Étalonnage », 32 « Effets d'image et modes de fusion », 33 « Fond vert et masque », 34 « Format vertical ou carré », 35 « Placer, agrandir et recadrer à la souris », 36 « Capturer l'écran, la webcam et le micro », 37 « Voix off et bruit de fond », 38 « Égaliseur, compresseur et plugins d'une piste », 39 « Multicaméra », 40 « Animations Lottie », 41 « Particules », 42 « Outils de la souris et pistes verrouillées », 43 « Menu du clic droit sur un clip » ; tutoriels 4, 5, 11, 21 et 28 mis à jour (panneaux repliables, barre d'outils, roulette, aperçu calculé, volume final) et images françaises refaites avec l'interface actuelle (français et anglais).
- **Ouvrir dans Pixane Photo** (clic droit sur une photo, dans la ligne de temps ou MÉDIAS) et **Envoyer l'image
  affichée à Pixane Photo** (clic droit sur une vidéo : l'image sous la tête de lecture, en PNG pleine taille).
- **Zoom qui suit la souris à chaque clic** (capture de l'écran, tutoriels) : images clés de zoom et de position
  posées d'elles-mêmes autour des clics ; à cocher dans la fenêtre de capture ou dans le clic droit du clip.
- **Modèles « Repères (tutoriels) »** : flèche, cercle d'attention, encadré, clic.
- **Agrandir ×2 / ×4 (IA)** (Real-ESRGAN, BSD-3) et **Ralenti fluide ×2 / ×4 / ×8 (IA)** (RIFE 4.25, MIT) dans le
  menu IA : copie calculée de la partie utilisée du clip, posée sur la piste du dessus. **À la publication : joindre
  agrandir-x4.onnx et ralenti-rife.onnx (D:\dev-pixane\agrandir) à la release « modeles-ia »** (empreintes dans
  src/modeles_ia.cpp).

## Corrections

- **Enlever un texte ou un élément** : la finition par l'IA vidéo (Wan VACE) inventait parfois un objet à la place de
  ce qu'on enlevait (voilier redessiné en jaune, carte blanche ou tête de bébé à la place d'une lettre, boule rouge à la
  place d'un logo). Chaque morceau refait est maintenant comparé au premier effacement et refusé s'il s'en écarte trop
  (le premier effacement est alors gardé) ; l'IA vidéo reçoit aussi « bateau, personne, objet… » parmi les choses à
  ne pas dessiner. Défaut présent dans la 0.21.1.
- Effets ajoutés : la case de valeur des réglages était trop étroite (« 7 » affiché pour 70).
- **Moteur IA commun à la Suite** : Pixane Photo et Pixane Video partagent un seul moteur IA, tenu par un petit gardien.
  Fermer l'un des logiciels ne coupe plus le moteur à l'autre ; le moteur s'arrête quand le dernier logiciel Pixane se
  ferme, même s'il plante (avant, un moteur pouvait rester ouvert et occuper plusieurs Go de mémoire jusqu'au
  redémarrage du PC).

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
