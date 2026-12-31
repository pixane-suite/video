# Feuille de route de Pixane Video

Liste des étapes décidées avec chrypox (même méthode que Pixane Photo). Cocher quand c'est fait (et mettre à jour
les guides docs/guide.fr.md et docs/guide.en.md).

**Dernière version publiée : 0.35.0** (30/12/2026, version normale : fin douce du son, 5.1 créé à partir de la stéréo et ajouté à des vidéos finies, pistes de son et canaux 5.1, dispositions des panneaux, grand élément immobile enlevé, bandeaux absents des exportations et projet écrasé corrigés ; avant : 0.34.0 du 26/12/2026 : chercher les textes dans tout le clip, avant / après, effacements préparés le jour et lancés plus tard, 10 bits sans HDR, temps de calcul annoncé, teintes HDR gardées ; avant : 0.33.0 du 25/12/2026 : montage et exportation HDR10 / HLG, Convertir en HDR, fichiers glissés de Windows sur la ligne de temps, couleurs des vidéos HDR, contrôle automatique après Enlever un texte, assistant IA avec 34 outils, aide dans le wiki ; avant : 0.32.0 du 21/12/2026 : débit maximal et compression en 2 passes à l'exportation, question pour lancer la file, ménage automatique du dossier de travail, exportations finies gardées après la fermeture, modifier le montage d'une exportation sur la ligne de temps, avertissements des pistes ; avant : 0.31.1 du 20/12/2026 : correction de la mise à jour par-dessus une question du démarrage ; avant : 0.31.0 du 20/12/2026 : arrêter la file d'exportation, finir le fichier en cours puis quitter, liste d'exportation enregistrée toute seule, zoom à l'endroit de la souris ; avant : 0.30.0 du 20/12/2026 : file d'exportation lancée par Démarrer, finir le fichier en cours, Refaire, ajouter une police, export en XML, logo blanc à l'exportation corrigé, lecture Pleine vraiment pleine ; avant : 0.29.0 du 19/12/2026 : Fusionner / Défusionner des clips, Codex, Gemini CLI et LM Studio branchés en un clic, lien et exportation corrigés ; avant : 0.28.1 du 19/12/2026 : plantage d'une transition après une photo corrigé, transitions et effets montrés sur de vraies photos animées, avertissements à l'exportation ; avant : 0.28.0 du 18/12/2026 : pastilles colorées et jauges d'occupation du PC, artiste / titre / année dans les vidéos, titres enlevés à la lettre avec couleurs exactes, fenêtre qui ne se fige plus à l'arrêt de la lecture ; avant : 0.27.2 du 17/12/2026 : pastille « Assistant IA connecté », Arrêter pendant le démarrage du moteur IA ; avant : 0.27.1 du 17/12/2026 : mise à jour automatique qui ne bloque plus quand un assistant IA est branché ; avant : 0.27.0 du 17/12/2026 : assistant IA branché en un clic, Ouvrir Claude Code, case dans l'installateur ; Enlever un texte : Arrêter, avertissement avant une longue partie, fenêtre qui ne se fige plus ; avant : 0.26.0 du 16/12/2026 : pilotage par un assistant IA, journal de fonctionnement et Signaler un bug, traductions par les utilisateurs, Préférences façon TwinPanel avec police et taille du texte ; avant : 0.25.0 du 15/12/2026 : Aide > Préparer un rapport pour l'auteur ; avant : 0.24.0 du 15/12/2026 : aperçu et exportation plus rapides en 4K, Enlever un texte lettre par lettre ; avant : 0.23.0 du 13/12/2026 : bandeau artiste et titre en 3 styles, titres de Pixane Motion réglables, montage consultable pendant un calcul, puissance de l'IA ; avant : 0.22.1 du 11/12/2026, pré-version non finie : qualité de l'aperçu corrigée ; avant : 0.22.0 du 11/12/2026 : agrandir et ralenti fluide par IA, Pixane Photo depuis Video, zoom qui suit la souris, repères, tutoriels 29 à 43, moteur IA commun ; avant : 0.21.1 du 10/12/2026). Version de travail : 0.35.0 (publiée).

## Fait

- [x] Étape 1 (décidée le 15/11/2026) : montage de base, titres, transitions, exportation MP4 (0.1.0 à 0.8.0) :
  import, ligne de temps, couper / déplacer / rogner, export en arrière-plan avec préréglages, titres, fondus,
  transitions, projets .pixvid, Préférences.
- [x] Copies allégées (0.9.0), son et vitesse (0.10.0), effets de base (0.11.0), titres animés (0.12.0).
- [x] Import d'un montage Premiere (Final Cut Pro XML, EDL) (0.13.0).
- [x] IA : sous-titres automatiques (0.14.0), détourage des personnes (0.15.0).
- [x] Idées 1 à 6 (0.16.0) : copier / coller, J/K/L et plein écran, vignettes, marqueurs, rassembler, rythme.
- [x] Préférences en onglets, aperçu dans une fenêtre à part ; Aide comme Pixane Photo (0.17.0).
- [x] Effets ajoutés (31 effets Pixane) et plugins OpenFX d'autres éditeurs (0.20.0).
- [x] 0.20.0 (03/12/2026) : rechercher dans ce qui est dit, traduire les sous-titres, carte graphique pour l'IA, réduire le bruit de l'image, packs Pixane, plugins audio VST3 et CLAP.
- [x] 0.21.1 (10/12/2026) : une icône pour chaque commande dans la barre d'outils (icônes seules, nom dans la bulle).
- [x] 0.21.0 (10/12/2026) : titres de Pixane Motion, file d'exportation (pause, modifier, enregistrer), lier des clips, Ctrl+Z après fermeture, images clés des effets ajoutés, barre d'outils personnalisable, qualité de l'aperçu, journal de bord, finition IA vidéo de l'effacement.

- [x] Langues traduites par les utilisateurs (16/12/2026) : classeur de traduction, essai sur son PC, aidants
  (comme TwinPanel). Pour intégrer une traduction reçue : la charger pour l'essayer, recopier le .json du dossier
  « traductions » dans ressources/langues, l'ajouter à ressources.qrc, une ligne dans src/aidants.cpp et dans la partie
  « Aidants » des deux README, puis `python outils/essai_langues.py`.

## À faire (ordre prévu : 7, 8, 10, 15, 9, puis 11 à 22, sauf décision contraire)

7. [x] Visualiseur audio (pochettes animées pour la musique) : 17/11/2026, à essayer par chrypox.
8. [x] Karaoké (paroles synchronisées) : 17/11/2026, à essayer par chrypox.
9. [x] Projets 9:16 et 1:1 avec recadrage automatique.
10. [x] Volume normalisé (EBU R128, libebur128) : 17/11/2026, à essayer par chrypox.
11. [x] Capture d'écran (tutoriels).
12. [x] Zoom sur la souris et flèches (tutoriels) (10/12/2026 : zoom qui suit la souris aux clics, modèles Repères).
13. [x] Voix off.
14. [x] Réduction du bruit de la voix (RNNoise).
15. [x] Ducking (musique baissée sous la voix) : 17/11/2026, à essayer par chrypox.
16. [x] Incrustation (fond vert) et masques.
17. [x] LUT et balance des blancs automatique.
18. [x] Images clés.
19. [x] « Ouvrir dans Pixane Photo » (10/12/2026 : photo, ou image affichée d'une vidéo).
20. [x] Traduction des sous-titres (02/12/2026 : Opus-MT en ONNX dans pixane-ia, 60 paires, par l'anglais si besoin).
21. [x] Recherche dans ce qui est dit (02/12/2026).
22. [x] Ralenti et upscale (10/12/2026 : par ONNX dans pixane-ia, pas par ComfyUI : Real-ESRGAN et RIFE 4.25).
- [ ] Publication (première version sur GitHub, sur accord de chrypox) : voir docs/A_PUBLIER.md.

## Idées notées en passant

- Après un effacement : ne plus avertir « le texte est encore visible juste à côté » quand cette partie est hors du clip coupé, et dire
  « l'élément » au lieu de « le texte » pour un élément.
- [x] **Créer un 5.1 à partir de la stéréo** (fait le 27/12/2026, avis d’écoute attendu) (accord de chrypox, 27/12/2026 ; après l'installateur de Photo) : aujourd'hui, exporter en
  5.1 laisse un son stéréo à l'avant. Option à l'exportation, deux méthodes : calcul simple (son commun au centre, ambiance à l'arrière,
  graves dans le caisson) ou IA (séparation voix / batterie / basse / reste déjà dans le logiciel, puis placement) ; réglage de la force
  de l'arrière. Possibilité de garder la **stéréo d'origine en première piste** et le 5.1 en deuxième, dans le même fichier. À contrôler :
  un 5.1 rejoué en stéréo doit rester proche de l'original.

- [x] **Fusionner / Défusionner** les clips d'une piste (demande de chrypox, fait le 19/12/2026) et « Lier les clips
  choisis » corrigé. Reste : le tutoriel ; plus tard, si demandé : vitesse et image figée sur un élément fusionné.

- **Piloter Pixane Video par un assistant IA** (15/12/2026, accord de chrypox, à faire après le lancement des essais Photo du soir) : serveur MCP local (127.0.0.1, jeton), case dans Préférences > IA décochée par défaut, texte d'installation à copier pour Claude Code / Claude Desktop ; commandes de montage, point de restauration par session, tout dans l'historique, panneau « Changements de l'assistant ». Ensuite : effets écrits par l'IA, puis Photo et Motion.

- **Aperçu amélioré par l'IA en direct** (noté le 07/12/2026, pas avant 2027) : DirectX 12 Shader Model 6.10 (« LinAlg Matrix ») donne accès aux unités d'IA des cartes NVIDIA (RTX 20 et plus), AMD (RX 9000) et Intel (Arc B) pendant l'affichage. Idée : agrandissement ou débruitage par IA de l'aperçu pendant la lecture. À regarder quand les pilotes publics et les outils seront prêts ; rien à gagner pour les gros modèles (Qwen, Flux…), déjà calculés par CUDA.
- **Demandes de chrypox du 06/12/2026 (exportation)** :
  1. notification Windows quand une exportation est finie (option à cocher dans les Préférences) ;
  2. pouvoir éteindre l'ordinateur quand toutes les exportations de la file sont finies : seulement par une case à cocher
     juste au-dessus ou en dessous de la liste des exportations (pas dans les Préférences) ; compte à rebours avec « Annuler ».
  3. (faits le 06/12/2026 : 1, 2, taille/cadence dans la file, mélodie de fin de liste, logos enregistrés)
  4. ✅ (fait, commit 5d17d88 : bouton Modifier de la file) **pouvoir éditer une exportation** de la file : rouvrir ses réglages, les changer, et
     elle repart de zéro. Seulement si elle n'est pas en cours (en attente, finie, annulée, en échec) : celle en cours, il
     faut la laisser finir ou l'arrêter d'abord.
- **Liste de chrypox du 05/12/2026 (à faire plus tard, numéros de sa liste ; ses fichiers d'exemple dans « video test »)** :
  - **A. Performance — ajouts du 06/12/2026** (enregistrement « problème/sacade export.mp4 » : V1 4K + V2 même clip recadré) :
    (1) ✅ clip recadré posé d'un bloc (24 → 27 i/s) ; (2) qualité de lecture 1/2, 1/4… : essayée, inutile ici (le temps
    est dans le décodage 4K), abandonnée ; (3) « Calculer l'aperçu » : existait déjà (Montage > Calculer l'aperçu des
    passages chargés, traits orange / vert sous la règle) ; le point 27 reste : mieux le faire connaître.
  - **A. Performance** (0.5, 26) : saccades sur ses projets en 1080p et en 4K (« Culture Club - Church of The Poison
    Mind.pixvid », dossier « séquence »), aussi avec effets et sous-titres. Pistes : « affine » lent en 4K, conversion et
    mise à l'échelle MLT sur un seul fil, aperçu à taille réduite, carte graphique ; plusieurs fils aussi à l'arrêt.
    Mesure : `PIXANE_ESSAI_SEUL=vitesse` d'essai_montage.
    Mesuré le 10/12/2026 (VP9 4K, 23,976 i/s) : ~32 i/s lues, en pleine taille comme en 1080p / 720p, et autant avec
    le décodage par la carte (MLT_AVFORMAT_HWACCEL=d3d11va ou cuda) : rien à gagner là, pas ajouté au logiciel. La
    lecture d'un seul clip 4K est donc en temps réel ; les saccades viennent des effets et des pistes superposées
    (voir « Calculer l'aperçu » et les proxys).
    ✅ Fait le 14/12/2026 (effets sur tous les cœurs, calculs par groupes de pixels) ; images/s en 4K (Corona, 30 i/s), avant → après : zoom 29 → 48, Ken Burns 29 → 47, rotation 29 → 38, opacité 17 → 32, netteté 18 → 32, vignette 19 → 41, titre 26 → 45, flou 30 → 41, fond flou + recadrage 15 → 22, fusion 13 → 23 (les deux derniers lisent deux vidéos 4K : le décodage fait la limite, les copies allégées règlent ce cas). Banc de mesure (15 situations) : `PIXANE_ESSAI_SEUL=banc`, PIXANE_ESSAI_VIDEO=<vidéo 4K>,
    PIXANE_ESSAI_BANC=<noms, facultatif>, PIXANE_ESSAI_IMAGE=<dossier des images témoins>.
  - **B. Exportation** (✅ fait le 05/12/2026) : (19) GPU peu utilisé, rapide jusqu'à ~50 %, puis très lent, bloquée vers 66-67 % (ProRes, autre
    projet à 0 % CPU / GPU ; voir export.mp4) ; (22) exportation dans un programme à part : comparer avec les autres
    logiciels ; (25) reprendre les réglages du fichier d'origine ; (15) proposer le nom du premier fichier posé ;
    (16) voir la vidéo dans la fenêtre d'exportation ; (17) logo : opacité, fondu, position… (image incrustation.png) ;
    (23) « égaliser le son » dans les réglages d'exportation ?
  - **C. Séquence / projet** (✅ fait le 05/12/2026 : Montage > Réglages du montage…, Fermer le projet) : (8) réglages de séquence à la création et à modifier ensuite (images « nouvelle séquence »,
    « réglage de la séquence ») ; (30) « 4K » en 3456 × 2160 au lieu de 3840 × 2160 ; (24) « Fermer le projet » ;
    (9) le visualiseur garde l'image quand on vide la ligne de temps.
  - **D. Ligne de temps** (✅ fait le 05/12/2026 ; (10) n'était pas un défaut : à 30 i/s, :29 puis la seconde suivante) : (3) un bandeau / titre ajouté coupe la piste V2 à la tête de lecture et ne va pas sur la piste
    choisie (V3) ; (4) graduation décalée (image « ligne du temps », 00:00:04:00) ; (5) clip plus court pendant le
    glisser qu'une fois posé, image noire après le trait jaune (« ajout de piste », « ajout de piste 2 ») ; (6) vignettes
    de la piste vidéo fausses (image « défaut ») ; (7) taper le temps au clavier ; (28) choisir plusieurs clips
    (Maj + clic, Ctrl + clic) ; (10) « 00:00:03:29 → 00:00:04:00 en une image » (vidéo « problème de temps ») : à vérifier.
  - **E. Effets** (✅ fait le 05/12/2026 : retourner, nombres à virgule, panneau EFFETS, 18 effets du son, fondus Flou et Brûlure de film, formes des fondus du son ; rotation et opacité en % existaient déjà) : (1) rotation, miroir, opacité en % ; (13) volet « Effets » sous « Transitions » (vidéo et son) ;
    (11) fins : fondu au noir, fondu de film… ; (12) fondus du son (gain constant, exponentiel…) et effets audio en
    volet ; (14) nombres à virgule dans les propriétés (recadrage…).
  - **F. Médias** (✅ fait le 05/12/2026 : couleur par sorte dans PROJET) : (2) couleur ou icône par sorte de fichier dans PROJET.
  - **G. IA** : (20) effacement de la personne pas encore assez propre (montage.mkv) (05/12/2026 : partie inventée plus nette, +23 à 27 % de netteté mesurée ; ProPainter et ROSE essayés ou estimés, écartés ; limite restante : ce qui n'est jamais visible est inventé par LaMa en 512) ; (29) couleur du texte des
    sous-titres, et pour le karaoké couleur du texte et du défilement (✅ fait le 05/12/2026 : couleurs dans
    Sous-titres automatiques et Sous-titres > Couleurs des sous-titres…).
  - **H. Divers** (✅ fait : (21) journal de bord, commit 1329702 ; (27) bulle d'aide de la pastille et tutoriel 11, 10/12/2026) : (21) journal des événements (log) ; (27) expliquer « Calcul de l'aperçu… ».

- **Modèles de titres, état au 01/12/2026** : fait : moteur commun (src/modeles_titres.*, descriptions JSON dans
  ressources/modeles, format des calques en tête de modeles_titres.h), fenêtre « Modèles de titres », « Nom et fonction »,
  mes modèles, arrivées et effets du logo et du texte (src/texte_anime.*). « Lieu et date » (temps qui défile : champ « temps » de genre choix, « {horloge} », titres::preparer(…, debutMontage)). « Réseaux sociaux », « Logo seul en 3D » (calque « centre ») ; 36 bandeaux fabriqués par outils/bandeaux.py (formes libres, dégradés, traits tracés, lumière, copies ; familles). À faire : puis Ajouter / Partager un modèle en fichier
  (extension **.pixmot**, celle de Pixane Motion, décidée le 16/11/2026) ; le bandeau artiste et titre garde son dessin à lui.
- **Modèles de titres (lower thirds) en fichiers** (idée de chrypox, 01/12/2026, pas décidée) : un fichier sans
  programme dedans (formes, textes, logo, images clés, champs à remplir), à ajouter et à partager.
- **Montages du futur logiciel d'animation de la suite** (01/12/2026, chrypox : « d'office, plus tard ») : Pixane Video
  devra les accepter (remplaçant d'After Effects ; nom choisi le 01/12/2026 : **Pixane Motion**). Prévoir un format
  commun avec les modèles de titres. Dans chaque modèle, l'utilisateur met son logo, ses couleurs, artiste, titre, date ;
  l'animation et l'effet 3D se font toujours, quel que soit le logo.
- **Liste proposée le 01/12/2026** (chrypox choisira ; entre parenthèses, le numéro ci-dessus), dans l'ordre conseillé :
  images clés (18) ; couleurs : roues, courbes, LUT, balance des blancs (17), histogramme et vectorscope ; voix off (13)
  et réduction du bruit (14) ; effets : flou, netteté, vignette, glitch, grain ; fond vert et masques (16) ; recadrage
  automatique 9:16 et 1:1 (9) ; capture d'écran et webcam (11) ; égaliseur et compresseur par piste ; cache de rendu de
  l'aperçu ; multicaméra avec calage par le son. Ensuite : 20, 21, débruitage de l'image (fait le 03/12/2026 : « Réduire le bruit », fftdnoiz) et agrandissement par IA (22, plus tard),
  Lottie, choix de la carte graphique (fait le 03/12/2026 : pour l'IA, Préférences). Écartés : nœuds / 3D, Dolby Vision, rendu distant, SDI, Blackmagic RAW, photo.
- **Tutoriels : EN COURS** (chrypox, 29/11/2026) : un tutoriel pour l'utilisation de **chaque fonction** (pas à
  pas, français et anglais), dans `docs/tutoriels/` ; captures par scénario (`outils/tutos/LISEZMOI.md`). Tutoriel
  interactif dans le logiciel : plus tard, quand tout sera fini. Liste :
  - Débuter : [x] 1 premier montage ; [x] 2 projets ; [x] 3 importer et ranger ; [x] 4 interface, dossiers, langue.
  - Monter : [x] 5 couper, déplacer, rogner ; [x] 6 pistes, image et son liés ; [x] 7 copier, coller, rassembler ;
    [x] 8 marqueurs et chapitres ; [x] 9 rythme ; [x] 10 vidéo d'une autre taille ; [x] 11 aperçu fluide, plein écran.
  - Image : [x] 12 couleurs et recadrage ; [x] 13 zoom, position, rotation, Ken Burns ; [x] 14 vitesse, image figée ;
    [x] 15 fondus et transitions.
  - Titres : [x] 16 simple et animé ; [x] 17 générique ; [x] 18 karaoké ; [x] 19 visualiseur audio.
  - Son : [x] 20 volume, points, niveau ; [x] 21 volume normalisé ; [x] 22 musique sous la voix.
  - IA : [x] 23 sous-titres et .srt ; [x] 24 détourer ; [x] 25 enlever un texte ou un objet fixe ; [x] 26 élément qui
    bouge ; [x] 27 voix.
  - Finir : [x] 28 exporter, reprendre un montage Premiere.
  - **À FAIRE PLUS TARD** (chrypox, 02/12/2026 : « il ne faudra pas oublier plus tard les tutos ») : les fonctions
    ajoutées depuis les 28 tutoriels. Nouveaux tutoriels : [x] 29 modèles de titres (galerie, bandeaux, arrivées et effets
    du texte et du logo, mes modèles) ; [x] 30 images clés ; [x] 31 étalonnage (roues, courbes, LUT, histogramme) ;
    [x] 32 effets d'image et modes de fusion ; [x] 33 fond vert et masque ; [x] 34 format vertical / carré et recadrage
    automatique ; [x] 35 placer, agrandir et recadrer à la souris ; [x] 36 capture de l'écran, webcam, micro ; [x] 37 voix off et
    réduction du bruit ; [x] 38 égaliseur et compresseur d'une piste ; [x] 39 multicaméra ; [x] 40 animations Lottie ;
    [x] 41 particules ; [x] 42 outils de la souris et pistes verrouillées ; [x] 43 menu du clic droit d'un clip (couleur,
    activer, vitesse et durée, changements de plan, canaux) ; [x] 44 lier et fusionner des clips ; [x] 45 assistant IA
    (faits le 19/12/2026). À revoir : [x] 4 (panneaux empilés, PROPRIÉTÉS
    repliables) ; [x] 5 (barre d'outils, roulette qui fait défiler, Alt + roulette pour le zoom) ; [x] 11 (aperçu
    calculé) ; [x] 21 et 28 (volume final à l'exportation) ; [x] captures où la ligne de temps a changé (en-tête plus
    large, cadenas, barre d'outils) : tutoriels 1 à 28 refaits en français et en anglais le 10/12/2026.
  - Tutoriels 47 à 54, français et anglais (26/12/2026) : tous les textes d'un clip, file d'exportation, qualité et poids,
    agrandir ou ralentir, traduire et chercher, effets du son, autres logiciels, packs.
- [x] « Supprimer et refermer l'espace » après un clip sans son décalait le son des clips suivants (vu et corrigé le
  30/11/2026).
- À vérifier (10/12/2026, vu en faisant le tutoriel 40) : une animation Lottie dont la première image clé d'un calque
  n'est pas à l'image 0 ne s'affichait pas bien (calque absent ou figé) ; voir si c'est ThorVG ou notre lecture.
  ✅ Vérifié le 10/12/2026 : non reproduit. ThorVG dessine juste des clés de position, d'opacité, de taille et une
  étoile qui commencent aux images 4, 8, 15 ou 20, et notre lecture (lottie_mlt.cpp) calcule bien l'image voulue.
- Vitesse : superposer un titre sur une vidéo 4K est lent à l'exportation (2,6 images/s mesurées, mélange « affine » de
  MLT) ; chercher plus rapide.
- [x] Suivi automatique d'un élément qui bouge (SAM 2.1 tiny, fait le 29/11/2026). Améliorable : restes d'ombre fine.
- [x] Mise à jour automatique comme Pixane Photo (fait le 29/11/2026). Plus tard, comme Photo : fenêtre « Nouvelles
  options disponibles » après une mise à jour sans questions (dès qu'une version publiée en ajoute une).
- Option « ffmpeg.exe externe » fourni par l'utilisateur pour x264 / x265 (hors du logiciel, licence GPL).
- Lecture Lottie (Bodymovin) avec ThorVG ou rlottie (MIT).
- Préréglage « Partage Emby » (chrypox, 25/11/2026, « pas maintenant ») : H.264 NVENC (p7, 2 passes, lookahead, AQ), AAC 256 kb/s, MP4 faststart, débit = 1,5 × celui de la vidéo d'origine (plafonné) ; lu partout sans réencodage. Ses VP9 actuels : 4K ~150 Mo, 1080p < 100 Mo pour ~4 min.
- Bouton « Page GitHub » dans À propos, le jour de la publication.
- [x] Enlever la voix d'une chanson / garder seulement la voix (HT-Demucs, MIT) — demandé par chrypox, fait le 17/11/2026.
- Séparation sur la carte graphique : il faudrait un modèle plus léger (le fp16 actuel manque de mémoire en DirectML sur 8 Go).
- [x] Exportation complète comme DaVinci / Photoshop (format, codecs, calcul, taille, qualité, son, préréglages à soi)
- [x] Taille différente du montage : question en posant le clip (ajuster, remplir, taille d'origine) — demandé par
      chrypox, fait le 29/11/2026.
- [x] AC3, E-AC3, DTS, 5.1 et son d'origine recopié à l'exportation — demandé par chrypox, fait le 29/11/2026.
  Brevets vérifiés le 10/12/2026 : AC3 libre depuis 2017, dernier brevet E-AC3 (US7516064) expiré le 30/01/2026, cœur DTS
  (seul encodé, en stéréo) libre ; les extensions DTS-HD ne sont pas utilisées.
      Écartés : TrueHD / MLP (son faux à la sortie de l'encodeur), DTS 5.1 (graves trop faibles), AC-4 (pas
      d'encodeur).
- **Vrai montage en 5.1 / 7.1** (chrypox, 29/11/2026, « plus tard » : le logiciel est pour tout le monde, certains
  voudront des pistes 5.1, DTS…) :
  - pistes et montage en stéréo, 5.1 ou 7.1 au choix du projet ; niveau à six / huit canaux ;
  - placer chaque son dans l'espace (avant, centre, arrière, graves) ; aperçu sur des enceintes 5.1 ;
  - DTS 5.1 : essayer l'ordre de canaux « 5.1(side) » et corriger les graves (0,08 au lieu de 0,25 aux essais) ; DTS en
    MP4 / MOV ; TrueHD / MLP : trouver pourquoi l'encodeur de FFmpeg sort un canal droit faux ;
  - plusieurs pistes de son du montage dans le fichier exporté (langues…) ; le choix de la piste, l'étiquette dans MÉDIAS, les canaux
    développés ou séparés en six pistes sont faits (27/12/2026) ;
  - préréglages « Home cinéma » (AC3 / E-AC3 5.1).
- [x] Enlever un texte / un élément : zoom, début et fin, parties successives, calcul par petits morceaux — demandé par
      chrypox, fait le 29/11/2026. Plus tard, à décider : suivre tout seul un élément qui bouge (modèle d'IA en plus).
- [x] Enlever un texte : lettres exactes d'un titre immobile, fondus mesurés, changements de plan (14/12/2026, 8 vrais
  titres comparés à la 0.23.0). Améliorable : titre qui grandit ou se déplace (encore refait en rectangle).
- [x] Enlever un texte d'une vidéo (titre, nom d'artiste, logo) par IA — demandé par chrypox, fait le 25/11/2026
      (vrais pixels des autres images + LaMa). À améliorer : vitesse (4K : ~1 min par seconde de texte).
  — demandé par chrypox, fait le 17/11/2026.
- Exportation : garder la transparence (ProRes 4444, Animation, PNG avec couche alpha), n'exporter qu'une partie
  (entre deux marqueurs), changer le nombre d'images par seconde.

### HDR10 (décidé le 24/12/2026 ; Dolby Vision abandonné par chrypox)

Essai du 24/12/2026 : MLT + hevc_nvenc écrivent bien un H.265 4K 10 bits marqué BT.2020 / PQ.

- [x] 1. Montage de vidéos HDR et export HDR10 / HLG en 10 bits, choix dans Exporter, pastille dans MÉDIAS (24/12/2026).
- [ ] Petit défaut ancien (vu le 24/12/2026) : à plusieurs fils, la 2e image d'un montage sort parfois un peu différente.
- [x] 1 bis. Titres, bandeaux, photos et vidéos normales (avec leurs effets et fondus) posés sur du HDR (24/12/2026).
- [x] 1 ter. Effets et fondus des vidéos HDR, transitions, modes de fusion, éléments fusionnés, logo en HDR (24/12/2026).
- [x] 1 quater. Texte ou élément enlevé (IA) et plugins OpenFX sur une vidéo HDR ; HDR10 et HLG mélangés (24/12/2026).
- [x] 2. Aperçu : image HDR ramenée en SDR pour être juste sur un écran normal ; vidéos HDR dans un montage SDR aussi (24/12/2026).
- [x] 3. « Convertir en HDR… » (luminosité étendue), sans promettre une vraie image HDR (24/12/2026).
- [x] 4. Préréglages « YouTube HDR » et « Télé HDR », tutoriel 46, installateur (24/12/2026).
- [x] 5. Essai sur une vraie vidéo HDR10 (Sol Levante, 26/12/2026).
- [ ] 5 bis. Regarder le résultat sur un vrai écran HDR (avec chrypox).

### Défauts trouvés en faisant les tutoriels (30/11/2026), corrigés le 30/11/2026

- [x] Marqueurs sur le rythme : aucun marqueur posé (src/fenetre.cpp, marqueursRythme : wasCanceled() lu après
  close(), qui compte comme une annulation).
- [x] Plantage à la fermeture (qwindows.dll, 0xc0000005) quand un clip a été posé ; arrive après la fin de main()
  Cause : RtAudio (MLT) détruit dans un autre fil que celui qui l'a créé ; corrigé dans mlt-pixane.patch.
- [x] PROPRIÉTÉS trop étroit : cases et boutons de vitesse (25 %, 50 %…) coupés à 420 px et moins.

### Après les leçons vidéo de Motion (accord de Christophe, 26/12/2026)

- [x] Dispositions des panneaux enregistrées sous un nom (comme Photo et Motion).
- [x] Disposition gardée aussi après un arrêt brutal ; panneau ramené si son écran est débranché en cours de travail. (fait le 27/12/2026, tutoriel 55)

### « Modifier dans Pixane Motion » pour un clip du montage (accord de chrypox le 27/12/2026, FAIT le 30/12/2026, tutoriel 59)

- [x] Clic droit sur un clip (même découpé) > Modifier dans Pixane Motion : projet .pixmot créé avec la vidéo d'origine, à la bonne taille, cadence
  et durée ; au retour, le résultat remplace le clip au même endroit (un seul Ctrl+Z).
- [x] Protections : original jamais modifié ; marge avant et après la coupe ; résultat calculé dans un format de haute qualité ; effets et son gardés
  dans Video (Motion reçoit l'image sans eux) ; .pixmot rangé à côté du projet, prévenir s'il manque ; « Revenir au clip d'origine » à tout moment.
- [x] Au début, refusés avec un message clair : clips HDR et clips à vitesse changée.
- [x] Déjà là, à réutiliser : src/projets_motion.* (ouvrirDansMotion, calcul), « Mettre à jour depuis Pixane Motion » (src/medias.cpp).
- [x] Essais, guide FR / EN, tutoriel, A_PUBLIER.

### Rendus de couleurs proposés (idées gardées par chrypox le 28/12/2026, pour plus tard)

- [ ] 1. « Proposer des rendus » : l'image du clip est analysée, plusieurs réglages sont essayés (Naturel, Cinéma, Chaud, Froid, Contrasté…) et les
  meilleurs montrés en vignettes ; un clic applique, les curseurs restent modifiables. D'abord par calcul simple, sans gros modèle d'IA.
- [ ] 2. « Mes rendus » : garder un étalonnage sous un nom, le remettre sur d'autres clips, l'exporter et l'importer dans un fichier. (Conseil : avec le 1.)
- [ ] 3. Couleurs d'une image de référence, pour accorder deux caméras (existe dans Pixane Photo : « Couleurs d'une autre image », à adapter).
- [ ] 4. Peut-être : régler le visage à part du reste de l'image.
- [ ] 5. Peut-être : reconnaître jour, nuit ou intérieur pour adapter le rendu à chaque plan.

### Terminer un son (demande de chrypox, 28/12/2026)

- [x] « Son : fin douce » dans les transitions du son, avec ses options (sans la voix, chute, résonance, silence final) ; tutoriel 58.
- [ ] Un fondu de son qui court sur deux clips qui se suivent (aujourd'hui : seulement sur le dernier).

## Packs et contenu à télécharger, pour toute la Suite (accord de Christophe pour le noter, 28/12/2026 ; pour plus tard)

- [ ] Les **packs Pixane** (.pixpack), déjà faits ici (src/packs.*), acceptés aussi par Motion et Photo : même format, un pack ajouté une fois sert aux trois.
- [ ] Fenêtre **« Contenu à télécharger »**, la même dans les trois logiciels : liste avec image, taille et licence, boutons **Installer** et
  **Retirer** ; le logiciel range tout au bon endroit ; packs **signés** comme les mises à jour.
- Principe : nos effets restent **dans** les logiciels (ils ne pèsent presque rien, et un projet s'ouvre pareil partout) ; seul le contenu lourd
  se télécharge à part.
