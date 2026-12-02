# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : aucune** (le dépôt pixane-suite/video n'existe pas encore).
Les installateurs gardent le numéro de travail (0.17.0 jusqu'au 02/12/2026, puis **0.18.0** à la demande de Christophe) ; rien de publié.

## Nouveautés (tout, pour la première publication)

- Projets **.pixvid** : nouveau, ouvrir, enregistrer, récents, sauvegarde automatique et récupération, rassembler
  un projet (médias copiés à côté).
- Import de vidéos, images et sons (MÉDIAS en vignettes ou en liste) ; copies allégées (proxys) pour un aperçu fluide.
- Ligne de temps à pistes libres : couper, déplacer, rogner, magnétisme, annuler / rétablir, copier / coller,
  coller les effets, son lié ou séparé, vignettes et formes d'onde, marqueurs, chapitres YouTube, marqueurs sur le
  rythme de la musique.
- Lecture J / K / L, aperçu agrandi en plein écran ou dans une fenêtre à part (F11).
- Son : volume, points de volume, niveau ; vitesse : ralenti, accéléré, marche arrière, image figée.
- Effets de base : couleurs, recadrage, zoom / position / rotation, Ken Burns.
- Titres (animés, texte défilant), fondus, 17 transitions.
- IA sur le PC : sous-titres automatiques (Whisper, .srt), détourage des personnes (MODNet).
- Import d'un montage Premiere Pro (Final Cut Pro XML, EDL).
- Exportation en arrière-plan avec file d'attente et préréglages (YouTube, Instagram, TikTok, famille…), NVENC.
- Préférences en onglets (affichage, aperçu, dossiers, sauvegarde, IA) ; taille de l'interface et des icônes ;
  thème clair / sombre ; français / anglais.
- Visualiseur audio : barres, barres en miroir, cercle ou onde qui bougent avec la musique (tout le son ou une
  piste), couleurs en dégradé, place, taille, sensibilité ; clip comme un titre, suit le son même déplacé.
- Karaoké : les mots des sous-titres se colorent au moment où ils sont chantés (temps de chaque mot donné par les
  sous-titres automatiques ; sinon répartis sur le sous-titre), couleur au choix.
- Voix et musique (IA, HT-Demucs) : enlever la voix d'une chanson (garder la musique) ou garder seulement la voix,
  au clic droit sur un clip ; calcul en arrière-plan, sur l'ordinateur ; case dans l'installateur.
- Égaliser le volume (EBU R128, libebur128) : même volume perçu pour tous les sons ou un clip, -14 / -16 / -23 LUFS,
  sans saturer.
- Baisser la musique sous la voix (ducking) : moments de voix trouvés tout seuls, points de volume posés sur la
  musique (retouchables), baisse et remontée réglables.
- Exportation complète : préréglages à gauche, tous les réglages à droite (format MP4 / MOV /
  MKV / WebM / GIF / suite PNG / son seul, codecs H.264, H.265, AV1, VP9, ProRes, FFV1…, carte NVIDIA, Intel Quick
  Sync ou processeur, taille, qualité ou débit, son), taille du fichier estimée, préréglages à soi ; nouveaux
  préréglages ProRes, carré, GIF, PNG, MP3, WAV.
- Enlever un texte (IA) : titre, nom d'artiste ou logo incrusté, au clic droit sur un clip, petit à petit (un texte
  après l'autre, les textes déjà enlevés restent enlevés), avec des rectangles ou au pinceau ; textes trouvés
  encadrés, à garder ou retirer, rectangles à tracer soi-même ; le vrai décor caché est cherché dans les autres images
  (mouvement de la caméra suivi), le reste inventé par LaMa ; calcul en arrière-plan, fichier jamais modifié.
- Enlever un élément (IA) : objet, tache, logo, passant… ; pour les textes et les éléments, début et fin de la partie à
  traiter, parties successives pour ce qui bouge, zoom dans la fenêtre, cadres à déplacer et à agrandir ; décor inventé
  par petits morceaux (plus net) et peinture plus précise.
- Suivre l'élément qui bouge (IA, SAM 2.1) : montré sur une seule image, il est retrouvé sur toutes les autres puis
  enlevé ; le décor refait est stable (il ne fourmille pas), même quand la caméra accompagne l'élément pendant tout le
  plan ; « Voir le suivi » pour vérifier ; case dans l'installateur et bouton dans les Préférences.
- Suivre l'élément : case « Inclure les parties fines (cordes, fils, antennes) ».
- Un seul Pixane Video ouvert : le relancer, ou double-cliquer sur un fichier, ramène la fenêtre déjà ouverte.
- Mise à jour automatique : « Télécharger et installer » (fichier vérifié par son empreinte, installation sans
  questions, réglages gardés, Pixane Video rouvert).
- Exportation du son en AC3, E-AC3 et DTS (stéréo), en 5.1 (AAC, Opus, AC3, E-AC3, FLAC, PCM) et « Son d'origine,
  recopié sans perte » (son non modifié, jamais réencodé) ; fichiers .eac3 et .dts à l'importation.
- Vidéo ou image d'une autre taille que le montage : question en la posant (ajuster, remplir, taille d'origine), « Ne
  plus demander », clic droit > Taille dans le montage, réglage dans Préférences > Montage.
- Titre « Bandeau artiste et titre (logo) » : artiste, titre et année demandés à l'ajout (lus dans le nom de la vidéo si
  possible), logo (PNG, SVG, JPEG, WebP, AI, PDF), couleurs et police gardés pour la prochaine fois, animation automatique :
  logo en relief (épaisseur et contour au choix), particules, flou de mouvement.
- Modèles de titres (menu Montage) : aperçu animé, champs (textes, logo, couleurs), « Nom et fonction », réglages
  enregistrés sous un nom comme ses propres modèles.
- Logo des titres (bandeau et modèles) : 7 arrivées et 7 effets au choix.
- Modèle de titre « Lieu et date », avec le temps qui défile au choix : code temporel du montage, chronomètre ou heure qui avance.
- Effets du texte : néon en tubes (allumage en grésillant), en deux couleurs, avec un cadre ; 20 autres effets (glitch, chrome, doré, ombre longue, craie, pochoir, LED, tampon, feu…).
- Fenêtre des modèles : catégories qui s'ouvrent et se ferment (modèles, bandeaux, arrivées, effets), grand aperçu ; bouton « Voir les arrivées et les effets… » dans PROPRIÉTÉS pour un titre déjà posé.
- Images clés : couleurs, recadrage, zoom, position, rotation et la nouvelle opacité changent au fil du clip (5 passages : régulier, doux, qui accélère, qui ralentit, par saut) ; losanges sur la ligne de temps.
- Étalonnage : roues ombres / tons moyens / lumières, courbes (luminance, rouge, vert, bleu), LUT .cube avec sa force, teinte vert / magenta, balance des blancs automatique ; Affichage > Histogramme et vectorscope.
- Voix off : Montage > Enregistrer une voix off… (micro au choix, niveau, décompte, montage qui défile, son coupé), posée sur une piste de son libre ; réduction du bruit de fond d'un clip de son (un peu / moyennement / beaucoup).
- Capture de l'écran (30 / 60 i/s, souris), de la webcam et du micro (pixane-capture.exe, H.264 par la carte graphique) ; posées à la tête de lecture, la webcam en petit dans le coin.
- Égaliseur 5 bandes et compresseur par piste audio (réglages tout faits, écoute en direct, limiteur).
- Aperçu calculé : les passages chargés sont calculés en tâche de fond pour une lecture fluide (trait vert / orange sous la règle), refaits seulement quand ils changent.
- Multicaméra : plusieurs prises calées automatiquement par leur son, puis choix de la caméra montrée pendant la lecture (touches 1 à 9, panneau des caméras).
- Animations Lottie (.json) : posées comme une vidéo, fond transparent, nettes à toutes les tailles, répétées si le clip est rallongé (ThorVG, MIT).
- Modes de fusion (Écran, Addition, Produit, Incrustation, Lumière douce / crue, Éclaircir, Assombrir, Différence) : vidéos de feu, fumée, étincelles sur fond noir posées sans le noir.
- Particules (à l'essai) : neige, pluie, confettis, étincelles, braises, poussière, bulles, étoiles ; quantité, taille, vitesse, vent, couleurs.
- Placer, agrandir et recadrer à la souris dans l'aperçu (vidéos, photos, titres, bandeaux…) : cadre avec poignées, bouton Recadrer, clic droit pour remettre à sa place.
- Effets d'image : flou, netteté, vignette, grain de film, glitch (0 à 100, avec images clés).
- Fond vert (couleur trouvée toute seule, tolérance, bords doux, reflet retiré) et masque rectangle / ellipse (bord doux, inversé, images clés).
- Format du montage vertical 9:16, carré 1:1, portrait 4:5 ou paysage, avec recadrage automatique : le cadre suit les personnes (IA), saute aux changements de plan.
- 36 bandeaux (effet derrière le texte) en 5 familles ; familles dans la fenêtre « Modèles de titres ».
- Modèles de titres « Réseaux sociaux » (bouton S'abonner qui se fait cliquer) et « Logo seul en 3D ».
- Texte des titres (titres simples, bandeau, modèles) : 11 arrivées lettre par lettre et 5 effets (reflet, lueur, dégradé,
  soulignement, épaisseur 3D).
- Contour du texte et du logo : transparence réglable.
- MÉDIAS, PROJET et TRANSITIONS l'un au-dessus de l'autre, chacun réductible à son titre.
- Aperçu : zoom à la roulette (aussi en plein écran), l'image agrandie se déplace en la glissant.
- Panneau PROJET : le fichier du projet et la liste de tous les fichiers utilisés (type, nombre d'utilisations, durée, taille, dossier ; fichiers introuvables en rouge).
- Tutoriels pas à pas illustrés, français et anglais (Aide > Tutoriels) : 1. Mon premier montage, 2. Les projets, 3. Importer et ranger, 4. La fenêtre, les dossiers et la langue, 5. Couper, déplacer, rogner, 6. Les pistes, 7. Copier et coller, 8. Les marqueurs, 9. Le rythme, 10. Une autre taille, 11. Aperçu fluide, 12. Couleurs et recadrage, 13. Zoom et mouvement, 14. Vitesse, 15. Fondus et transitions, 16. Les titres, 17. Le générique, 18. Le karaoké, 19. Le visualiseur audio, 20. Le volume, 21. Égaliser le volume, 22. La musique sous la voix, 23. Les sous-titres, 24. Détourer une personne, 25. Enlever un texte, 26. Un élément qui bouge, 27. La voix, 28. Exporter et reprendre un montage.
- Aide comme Pixane Photo : fenêtre Guide (chapitres, recherche), F1 Raccourcis, recherche de mise à jour (sur
  demande ou au démarrage), À propos avec Licence et Éléments tiers.

## Corrections

- Fenêtre des arrivées et effets des titres : l'aperçu agrandit le titre (les arrivées se ressemblaient quand le bandeau était tout petit dans l'image).

- Suivre l'élément : contour regardé de près à chaque image (bord du chapeau, mains, semelles n'étaient pas pris). Les
  anciens résultats sont refaits à l'ouverture du projet.
- Enlever un élément qui bouge : le décor inventé changeait à chaque image (fourmillement, morceaux collés de travers)
  quand la caméra suivait l'élément ; il est maintenant suivi point par point, net et stable, et calculé environ quatre
  fois plus vite. Les anciens résultats sont refaits à l'ouverture du projet.
- Sous-titres automatiques : coupés aux silences, temps de chaque mot beaucoup plus justes (karaoké aussi), lignes
  équilibrées ; plus de paroles affichées pendant une introduction musicale, ni de lignes inventées répétées.
- Enlever un objet (IA) : l'avancement dit « Objet à enlever » (au lieu de « Texte à enlever »).
- Sous-titres automatiques beaucoup plus rapides sur les longues vidéos : le son était préparé en décodant aussi
  toutes les images (3 min 30 de vidéo 1080p : 11 minutes, maintenant 23 secondes).
- Exportation : un son impossible à encoder donne une erreur (avant : « fini », avec un fichier muet). Opus mono :
  débit limité à 256 kb/s.
- Zoom, position et rotation d'un clip en hauteur : l'image restait enfermée dans sa bande au milieu.
- Changer un effet d'un clip faisait revenir les textes enlevés par l'IA.
- Générique et texte défilant : taper le texte bloquait le logiciel (des centaines d'images redessinées) ; la durée suit
  maintenant le texte, et un générique coupé continue au lieu de recommencer.
- Visualiseur audio : les places à gauche et à droite restaient au milieu.
- Supprimer et refermer l'espace : après un clip sans son, les images reculaient sans leur son (décalage) ; image et
  son liés reculent maintenant toujours ensemble, sans rien écraser.
- Marqueurs sur le rythme de la musique : aucun marqueur n'était posé.
- Plantage à la fermeture après avoir posé un clip (son).
- PROPRIÉTÉS : boutons de vitesse et cases coupés ; tout tient maintenant dans la largeur du panneau.

## À mettre à jour le jour de la publication

- [ ] Vérifier les brevets E-AC3 et DTS (AC3 : expirés) avant de livrer ces encodeurs ; ne pas utiliser les marques ni
      les logos Dolby / DTS dans les textes de présentation.
- [ ] Numéro de version (`CMakeLists.txt`, ligne `project(PixaneVideo VERSION …)`, et la ligne en tête des guides)
      selon la règle A.B.C.
- [ ] Créer le dépôt **pixane-suite/video** (même présentation que pixane-suite/photo : README français / anglais,
      image de la licence, « Ce que Pixane Video sait faire », guide recopié dans le README, captures d'écran).
- [ ] Ajouter le bouton **Page GitHub** dans À propos (`src/aide.cpp`, comme Pixane Photo).
- [ ] FEUILLE_DE_ROUTE : ligne « Dernière version publiée ».
- [ ] Issue « Feuille de route » sur GitHub (Ajouté récemment, En cours, Prévu).
- [ ] Notes de version (« ## Nouveautés », « ## Corrections ») à partir des listes ci-dessus, sans pied
      « Generated with Claude Code ».
- [ ] Page de l'organisation (`pixane-suite/.github`, `profile/README.md`).
- [ ] Déposer le modèle **lama-pixane.onnx** (LaMa adapté pour DirectML, 208 Mo, SHA-256 7a89f9a4…) dans une version
      « modeles-ia » de pixane-suite/video : c'est l'adresse de téléchargement de `modelesia::lama()`. Fichier :
      D:\dev-pixane\ia-texte\modeles\lama_dml.onnx (fabriqué par D:\dev-pixane\ia-texte\corrige_lama.py).
- [ ] Installateur, push, release GitHub, ligne au JOURNAL ; puis vider ce carnet.
