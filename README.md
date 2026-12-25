# Pixane Video

**Français** · [English](README.en.md)

Fait partie de la **[Suite Pixane](https://github.com/pixane-suite)** : des logiciels gratuits qui se ressemblent et partagent le même moteur IA. Pixane Video est le deuxième, après [Pixane Photo](https://github.com/pixane-suite/photo).

> [!WARNING]
> **Version en cours de développement, pas encore finie (0.x).** Pixane Video s'ouvre, lit, monte et exporte, mais des fonctions manquent encore, d'autres peuvent changer, et il reste sûrement des défauts. La première version finie portera le numéro **1.0.0**. Gardez une copie de vos fichiers importants, et n'hésitez pas à signaler ce qui ne va pas (voir plus bas).

Logiciel de **montage vidéo** gratuit pour Windows, avec de l'intelligence artificielle **qui tourne entièrement sur votre PC**. Interface en français et en anglais. Pour tous les usages : clips musicaux et pochettes animées, vidéos pour les réseaux sociaux, vidéos de famille et de voyage, tutoriels et captures d'écran.

**Pour qui ?** Pixane Video est pensé pour celles et ceux qui débutent en montage, ou qui en ont peu l'expérience : les outils vont à l'essentiel, l'IA se charge du travail difficile, et l'aide explique chaque réglage pas à pas, avec 46 tutoriels illustrés. Pixane Video n'a pas la prétention de remplacer des programmes comme Premiere Pro, DaVinci Resolve ou Kdenlive, qui restent la référence pour un travail poussé : il veut rendre le montage vidéo accessible à tous.

> **Aucune IA en ligne.** Pixane Video n'envoie jamais vos vidéos sur Internet : sous-titres, détourage, voix et musique, textes enlevés… tout est calculé sur votre ordinateur, avec des modèles installés sur votre disque. Pas de compte, pas d'abonnement, pas de filigrane, pas de limite.
>
> **L'IA de Pixane Video travaille sur votre ordinateur, pas en ligne dans le cloud.** Un service payant, qui calcule sur de gros serveurs, sera souvent plus rapide : un peu d'attente, c'est le compromis que Pixane vous propose. En échange, c'est gratuit et vos vidéos restent chez vous. Plus votre ordinateur est puissant, surtout la **carte graphique**, moins il faut attendre. Voir [Configuration](#configuration).

## Ce que Pixane Video sait faire

**Montage**
- Projets **.pixvid** : récents, sauvegarde automatique et récupération après un plantage, rassembler un projet (médias copiés à côté)
- Import de vidéos, images et sons (MP4, MOV, MKV, WebM, AVI, MTS, ProRes, AV1, PNG, JPEG, WebP, MP3, WAV, FLAC…), clips **avec transparence** (ProRes 4444, suite PNG, WebM VP9) et **animations Lottie** (.json)
- **Fichiers glissés d'un dossier Windows** directement sur la ligne de temps, un ou plusieurs, posés à la suite
- Ligne de temps à pistes libres : couper, déplacer, rogner, magnétisme, annuler / rétablir, copier / coller, coller les effets, son lié ou séparé, vignettes et formes d'onde ; **outils de la souris** (rasoir, rogner et décaler la suite, déplacer une coupe, glisser le contenu…), **pistes verrouillables**, couleur des clips, menu du clic droit complet
- **Lier des clips** (image, son…) pour les déplacer, couper et rogner ensemble ; **Ctrl+Z rouvre même un projet fermé**
- Marqueurs, chapitres YouTube, marqueurs posés **sur le rythme** de la musique
- **Multicaméra** : plusieurs prises calées toutes seules par leur son, choix de la caméra pendant la lecture (touches 1 à 9)
- Lecture J / K / L, aperçu en plein écran ou dans une fenêtre à part, zoom dans l'aperçu ; copies allégées (proxys) et **aperçu calculé** en tâche de fond pour une lecture fluide ; **qualité de l'aperçu** réglable (pleine à 1/16)
- Montage horizontal, **vertical 9:16**, carré ou 4:5, avec **recadrage automatique** qui suit les personnes
- Import d'un montage **Final Cut Pro XML / EDL** (exporté par d'autres logiciels de montage) et **export du montage en Final Cut Pro XML**

**Image**
- Couleurs, **étalonnage** (roues, courbes, LUT .cube), histogramme et vectorscope
- **Placer, agrandir et recadrer à la souris** dans l'aperçu ; zoom, position, rotation, Ken Burns, **images clés** (aussi sur les effets ajoutés)
- Effets : flou, netteté, vignette, grain, glitch, **réduction du bruit de l'image** ; **fond vert**, masques ; **modes de fusion** (Écran, Addition, Produit…)
- **31 effets à empiler** avec une galerie (lueur, fuite de lumière, flou de mouvement, vagues, kaléidoscope, bande dessinée, peinture à l'huile, VHS, vieux film…) et **plugins OpenFX** d'autres éditeurs
- Vitesse : ralenti, accéléré, marche arrière, image figée ; **ralenti fluide ×2 / ×4 / ×8 (IA)**
- Fondus et 17 transitions ; **particules** (neige, pluie, confettis, étincelles…, à l'essai)

**Titres**
- **Ajouter une police** (.ttf, .otf, .ttc ou le .zip téléchargé) ; titres simples et animés, texte défilant, **générique**, 11 arrivées lettre par lettre, 25 effets du texte (néon, chrome, doré, glitch…)
- **Titres de Pixane Motion** : modèles enregistrés dans Pixane Motion, posés à la tête de lecture et réglables avec un aperçu animé (textes, logo, police, couleurs, tailles)
- Modèles de titres (nom et fonction, lieu et date, réseaux sociaux, logo en 3D), **36 bandeaux**, bandeau « artiste et titre » avec logo pour les clips musicaux (styles Pixels, Vinyle, Onde sonore)
- **Karaoké** : les mots se colorent au moment où ils sont chantés ; **visualiseur audio** (barres, cercle, onde)

**Son**
- Volume, points de volume, niveau ; **égaliser le volume** (EBU R128) ; **baisser la musique sous la voix** automatiquement
- Égaliseur et compresseur par piste, **plugins audio VST3 et CLAP** ; **voix off** ; réduction du bruit de fond

**Intelligence artificielle, sur votre PC**
- **Sous-titres automatiques** (Whisper), .srt, temps de chaque mot ; **traduire les sous-titres** (24 langues, Opus-MT) ; **rechercher dans ce qui est dit**
- **Détourer une personne** (sans fond vert)
- **Enlever la voix** d'une chanson ou garder seulement la voix (HT-Demucs)
- **Enlever un texte ou un élément** d'une vidéo (titre incrusté, logo, passant…), même s'il bouge (SAM 2.1 + LaMa) ; un titre immobile est enlevé lettre par lettre, le vrai décor entre les lettres est gardé ; finition par l'**IA vidéo** (Wan 2.1 VACE) pour une zone refaite sans tache
- **Agrandir ×2 / ×4** une vidéo (Real-ESRGAN) et **ralenti fluide** par images inventées (RIFE)
- Choix de la **carte graphique** qui fait les calculs de l'IA et de la **puissance** utilisée ; le montage reste consultable pendant un calcul
- **Piloter Pixane Video par un assistant IA** (**Claude, Codex, Gemini CLI, LM Studio** branchés en un clic ; **Cursor, VS Code avec Copilot** et autres assistants compatibles MCP, à la main) : il lit le montage et le modifie, chaque changement peut être gardé ou refusé ; **IA > Ouvrir Claude Code** l'ouvre déjà branché

**Capture et exportation**
- Capture de l'écran, de la webcam et du micro ; **zoom qui suit la souris** à chaque clic et modèles **Repères** (flèche, cercle, encadré, clic) pour les tutoriels
- **Ouvrir une photo dans Pixane Photo** ou lui envoyer l'image affichée d'une vidéo
- **File d'exportation** en arrière-plan avec préréglages (YouTube, Instagram, TikTok, famille…) : MP4, MOV, MKV, WebM, GIF, suite PNG, son seul ; H.264, H.265, AV1, VP9, ProRes… par la carte graphique (NVIDIA, Intel Quick Sync) ou le processeur ; son stéréo ou 5.1 ; **volume final** réglé (-14, -16 ou -23 LUFS) pour que chaque vidéo sonne aussi fort
- File d'exportation lancée quand vous le voulez (**Démarrer**) : **pause et reprise**, **arrêter** toute la file ou un seul export, finir le fichier en cours avant de s'arrêter ou de quitter, **modifier** ou **refaire** un export fini, **liste enregistrée toute seule** pour la finir plus tard, nom déjà pris signalé ; **logo** placé à la souris ; notification et extinction du PC à la fin ; exportations finies gardées après la fermeture, **montage d'une exportation modifié sur la ligne de temps**
- **Qualité constante, débit maximal** et **compression en 2 passes** (VP9, AV1) pour des fichiers légers ; pistes coupées ou masquées et vidéos sans son signalées avant d'exporter ; **ménage automatique** du dossier de travail
- **HDR10 et HLG** : une vidéo HDR est montée et exportée en vrai HDR 10 bits, fichier vérifié à la fin (préréglages YouTube HDR et Télé HDR), ou en couleurs normales sans devenir terne ; **Convertir en HDR** donne plus de lumière à une vidéo normale

**Confort**
- Interface en **français** et en **anglais**, **traduisible par chacun dans sa langue** (classeur Excel à remplir, essayé tout de suite) ; thème clair ou sombre, **police et taille du texte** au choix, taille de l'interface de 75 % à 200 % ; **occupation du PC** (processeur, carte graphique, mémoires) en bas de la fenêtre
- **Barre d'outils personnalisable** ; **journal de fonctionnement** sans rien de personnel et **Signaler un bug** (fiche GitHub préparée, rien n'est envoyé tout seul)
- Guide intégré avec recherche (F1) et **46 tutoriels** pas à pas illustrés ([premier tutoriel](docs/tutoriels/fr/01-premier-montage.md))
- **Packs Pixane** (.pixpack) : LUT, animations Lottie, vidéos d'effets et modèles de titres à ajouter, créer et partager
- **Mises à jour en un clic**, **signées par l'auteur** et vérifiées avant d'être installées

![Pixane Video : trois clips, un titre et une musique sur la ligne de temps ; à droite, PROPRIÉTÉS et les changements faits par un assistant IA](installateur/images/capture-fr.png)

## Configuration

| | Minimum | Conseillé |
|---|---|---|
| **Système** | Windows 10 ou 11, 64 bits | Windows 11, 64 bits |
| **Carte graphique** | Compatible DirectX 12 (NVIDIA, AMD ou Intel) | NVIDIA RTX ou récente, 8 Go de mémoire |
| **Mémoire vive** | 8 Go | 16 à 32 Go |
| **Disque** | 1 Go pour le programme, 1,2 Go de plus pour tous les modèles IA | SSD, avec de la place pour les copies allégées |

Pixane Video a été testé sur une **RTX 3060 Ti (8 Go) avec 32 Go de mémoire vive**. Sans carte NVIDIA, tout marche ; l'exportation H.264 / H.265 et l'IA passent alors par le processeur ou une autre carte (plus lent).

## Télécharger

**[Pixane Video pour Windows](../../releases)** (installateur 64 bits, `Pixane-Video-Setup-<version>-64bits.exe`, environ 77 Mo). Les versions 0.x sont marquées « Pre-release » : elles ne sont pas finies.

L'installateur propose de télécharger les modèles d'IA, chacun avec sa case (et modifiable ensuite dans les Préférences) : sous-titres automatiques (Whisper large-v3-turbo, 574 Mo, MIT), détourage (MODNet, 26 Mo, Apache-2.0), voix et musique (HT-Demucs, 166 Mo, MIT), enlever un texte (PP-OCRv4 et LaMa, 213 Mo, Apache-2.0), suivre un élément (SAM 2.1 tiny, 165 Mo, Apache-2.0).

> **Message « Windows a protégé votre ordinateur » :** Pixane Video est gratuit et n'est pas signé, car un certificat de signature est payant chaque année. Windows affiche donc ce message tant que le programme n'est pas assez connu. Cliquez sur **Informations complémentaires**, puis sur **Exécuter quand même**. Vérifiez que le fichier vient bien de cette page ; son empreinte SHA-256 est donnée avec chaque version.

Pour demander une fonction ou signaler un problème : ouvrez une [« Issue »](../../issues) ; pour une question, les [Discussions](../../discussions). Voir [`CONTRIBUTING.md`](CONTRIBUTING.md).

## À l'origine de ce projet (Pourquoi et comment ?)

Après **Pixane Photo**, je voulais un logiciel de montage vidéo gratuit, simple à prendre en main, qui fasse aussi le travail difficile avec de l'IA sur le PC : sous-titres, détourage, enlever un texte ou la voix d'une chanson… sans abonnement et sans envoyer ses vidéos sur Internet. Pixane Video garde la même apparence que Pixane Photo, pour que l'on s'y retrouve tout de suite.

### Une totale transparence avec vous :

Je tiens à être 100 % honnête avec tout le monde : **je ne suis pas programmeur et je ne parle pas d'autre langue que le français**.

> **« Je ne suis pas développeur : c'est une IA qui a tapé l'essentiel du code, moi j'ai donné les idées. Si ça ne vous convient pas, à vous de vibe coder la vôtre ! »**

Pour mener à bien **Pixane Video**, je me suis fait aider par l'intelligence artificielle **Claude Code** : elle m'a accompagné tout au long du projet, pour transformer mes idées en programme et pour préparer la version anglaise, afin que le logiciel soit accessible au plus grand nombre.

Le programme est partagé ici tel quel, de bon cœur, dans le seul but d'être utile. Il est entièrement gratuit, mais comme vous pourrez le lire dans la section Licence ci-dessous, il reste protégé pour garantir qu'il ne soit jamais commercialisé.

Bienvenue à tous les futurs utilisateurs de Pixane Video !

## Guide

Ce qui suit est le guide complet. C'est le même texte que le fichier `docs\guide.fr.md` livré avec le programme et affiché dans sa fenêtre **Aide > Guide de Pixane Video** (avec une recherche ; **F1** l'ouvre sur les raccourcis). Les tutoriels sont dans [`docs/tutoriels/fr`](docs/tutoriels/fr).

<!-- guide -->
*Version 0.33.0 — **version en cours de développement, pas encore finie** : des fonctions manquent, d'autres peuvent encore changer ou avoir des défauts.*


## La fenêtre

- **MÉDIAS** (à gauche) : les fichiers importés, en vignettes (petites, moyennes, grandes) ou en liste (nom,
  durée, taille) : bouton d'affichage en haut à droite du panneau.
- **Moniteur** (au centre) : l'image du montage, le temps (heures:minutes:secondes:image) et les boutons de lecture.
- **Occupation du PC** (au milieu de la barre du bas) : jauges du processeur (CPU), de la carte graphique (GPU), de sa
  mémoire (VRAM) et de la mémoire du PC (RAM), une mesure par seconde ; verte jusqu'à 60 %, orange jusqu'à 85 %, rouge
  au-delà. Détail dans la bulle d'aide ; masquable dans **Affichage > Afficher l'occupation du PC**.
  Clic droit > **Retirer les médias non utilisés** enlève de la liste tout ce qui n'est pas sur la ligne de temps (les fichiers
  restent sur le disque). Un fichier ne peut pas être effacé ni renommé dans Windows tant qu'une vidéo ou un son est **dans le
  montage ouvert**, ou tant qu'une **exportation** qui l'utilise n'est pas finie. Ailleurs, il est libéré aussitôt. Si vous
  l'effacez puis revenez en arrière avec Ctrl+Z, son clip est enlevé et Pixane Video le signale.
- **PROJET** (sous MÉDIAS) : le fichier du projet et la liste de tous les fichiers qu'il utilise.
- **TRANSITIONS** (sous PROJET) : les transitions, à glisser sur la ligne de temps.
- Ces trois panneaux sont l'un au-dessus de l'autre. Un clic sur la **flèche** ou le **nom** d'un panneau le **réduit** à
  son titre ou le **déplie** ; le choix est gardé. Au départ, PROJET et TRANSITIONS sont réduits. Les deux boutons à
  droite détachent le panneau ou le ferment.
- **Aperçu** : la **roulette** zoome à l'endroit de la souris (jusqu'à 20 fois) ; l'image agrandie se **déplace** en la
  glissant. Le pourcentage s'affiche en haut à droite (100 % : un pixel de la vidéo = un pixel de l'écran) ; un clic
  dessus remet l'image entière. Pareil dans l'aperçu agrandi (F11). L'exportation n'est pas changée.
- **PROPRIÉTÉS** (à droite) : les informations du média choisi, ou les réglages du clip, du titre ou de la
  transition choisis sur la ligne de temps. Un clic sur le titre d'une partie (▾ VOLUME, ▾ EFFETS…) la **replie** ou
  la déplie ; Pixane Video s'en souvient.
- **LIGNE DE TEMPS** (en bas) : les pistes vidéo (**V1**, **V2**… ; les titres vont sur la piste choisie, V2 sinon) et les pistes audio
  (**A1**, **A2**…).

Chaque panneau peut être caché ou remis par le menu **Affichage**.

## Projets

- Un projet est un fichier **.pixvid** : il garde tout le montage (pistes, clips, coupes, titres, fondus,
  transitions), la liste MÉDIAS et la place de la tête de lecture. Les vidéos, sons et images ne sont **pas copiés**
  dedans : le projet retient où ils se trouvent.
- **Fichier > Enregistrer** (**Ctrl+S**, ou le bouton disquette) ; **Enregistrer sous…** (**Ctrl+Maj+S**) pour une
  copie sous un autre nom. Dossier proposé la première fois : `Documents\Pixane Video`.
- **Fichier > Ouvrir un projet…** (**Ctrl+O**, ou le bouton dossier), **Projets récents**, ou double-clic sur un
  fichier .pixvid. **Nouveau projet** (**Ctrl+N**) : un montage vide ; la fenêtre **Réglages du montage** s'ouvre
  pour choisir sa taille et sa cadence (voir plus bas). **Fermer le projet** (**Ctrl+Maj+W**) : le montage, les
  MÉDIAS et l'image de l'aperçu sont vidés.
- **Montage > Réglages du montage…** : la **taille de l'image** et la **cadence** (images par seconde) du montage.
  À gauche, des préréglages : HD 1080p, UHD 4K (3840 × 2160), 4K cinéma (4096 × 2160), 2K, 720p, vertical 9:16,
  carré, portrait 4:5, vertical 4K, chacun en plusieurs cadences (23,976 à 60 i/s) ; à droite, la description et
  les réglages à la main. **Automatique** (le choix de départ) : le premier clip vidéo posé décide, comme avant.
  La cadence ne change que sur un montage **vide** (les positions sont comptées en images) ; la taille peut changer
  à tout moment (par exemple une vidéo filmée en 3456 × 2160 posée dans un montage UHD 4K 3840 × 2160). Si des clips
  déjà posés n'ont plus la taille du montage, une question suit : **ajuster** (toute l'image, bandes noires sur les
  côtés si besoin), **remplir** (bords coupés) ou **taille d'origine** ; le choix vaut pour tous ces clips.
  La ligne **Montage**, en tête du panneau PROJET, montre la taille, la cadence et la durée du montage ; un
  double-clic (ou clic droit) ouvre aussi ces réglages.
- Le titre de la fenêtre montre le nom du projet ; une **\*** veut dire « modifié, pas encore enregistré ». En
  fermant, en ouvrant un autre projet ou en commençant un nouveau, Pixane Video propose d'enregistrer.
- Si les médias ont été déplacés **avec** le projet (dans le même dossier ou un sous-dossier), ils sont retrouvés.
  Un fichier introuvable est signalé : ses clips sont retirés (rouvrir sans enregistrer après avoir remis le fichier
  en place les fait revenir).
- **Sauvegarde automatique** : chaque minute (réglable dans les Préférences) si le montage a changé, dans
  `%LOCALAPPDATA%\Pixane\Pixane Video\sauvegardes`. Si Pixane Video s'est fermé anormalement (panne, plantage),
  il propose au démarrage suivant de **récupérer** le montage.
- **Un seul Pixane Video ouvert** : le relancer, ou double-cliquer sur un projet ou un média, ramène la fenêtre déjà
  ouverte (le projet s'y ouvre, le média va dans MÉDIAS). Aucune deuxième fenêtre ne s'ouvre.
- **Fichier > Rassembler le projet…** : copie le projet et tous les fichiers qu'il utilise (clips et panneau
  MÉDIAS) dans un seul dossier (`<nom>.pixvid` + sous-dossier `Médias`). Pratique pour passer le montage sur un
  autre ordinateur, un disque externe ou l'archiver. Les fichiers d'origine ne sont pas touchés ; le dossier
  rassemblé peut ensuite être déplacé n'importe où.

## Préférences

**Édition > Préférences…** (**Ctrl+,**) : les rubriques sont à gauche, la page choisie à droite (la fenêtre rouvre sur
la dernière rubrique vue).

- **Affichage** : langue (avec, en dessous, **Traduire Pixane Video dans une autre langue**, qui se déplie : voir
  « Langue »), thème (comme Windows, clair, sombre), **police** et **taille du texte** (9 à 28 points ; police vide :
  Segoe UI, celle de Pixane), taille de l'interface (75 à 200 %), taille des icônes des outils, hauteur des pistes. La
  langue et la taille de l'interface changent au redémarrage (Pixane Video propose de redémarrer tout de suite) ; le
  reste, police et taille du texte comprises, change aussitôt dans toutes les fenêtres. La police et la taille du texte
  changent les textes seulement ; la taille de l'interface agrandit tout (textes, icônes, boutons).
- **Aperçu** : l'**aperçu agrandi** (F11, double-clic sur l'aperçu) en **plein écran** ou **dans une fenêtre à
  part** (déplaçable et redimensionnable, elle garde sa place et sa taille d'une fois à l'autre) ; l'**écran** où il
  s'ouvre (automatique : le 2e écran s'il y en a un) ; les **copies allégées** (voir plus bas).
- **Montage** : que faire d'une vidéo ou d'une image d'une autre taille que le montage (demander, ajuster, remplir,
  taille d'origine) ; notification de Windows quand une exportation est finie, mélodie à la fin de la liste.
- **Dossiers** : projets (`Documents\Pixane Video`), exportations (`Vidéos`, ou le dernier dossier choisi en
  exportant), sauvegardes automatiques et **dossier de travail** (`%LOCALAPPDATA%\Pixane\Pixane Video\travail`).
  **Parcourir…** pour en choisir un autre, la flèche pour revenir au dossier de base. Le dossier de travail contient
  des fichiers refaits automatiquement (images des titres, motifs des transitions, copies allégées, vignettes, formes
  d'onde, calculs du détourage…). Sa taille est affichée ; **Vider le dossier de travail** libère la place sans
  toucher aux projets, aux médias ni aux exportations. **Ménage automatique** : au démarrage, en arrière-plan, les
  fichiers qui n'ont pas servi depuis le nombre de jours choisi (30 de base) sont effacés, et l'aperçu calculé peut être
  limité à une taille (en Go ; les plus anciens partent d'abord). Seulement ce qui se refait tout seul (aperçu calculé,
  copies allégées, vignettes, formes d'onde) ; ceux du montage ouvert ne sont jamais effacés, ni les calculs de l'IA
  (texte enlevé, voix séparées, détourage), longs à refaire. Les deux cases se décochent.
- **Sauvegarde** : sauvegarde automatique toutes les 1, 2, 5 ou 10 minutes, ou jamais.
- **Intelligence artificielle** : langue parlée des vidéos (choix de départ des sous-titres automatiques) ;
  télécharger ou supprimer les modèles des sous-titres automatiques (548 Mo), du détourage des personnes (25 Mo) et
  de la séparation voix / musique (166 Mo) ; **carte graphique pour l'IA** : sur un ordinateur à plusieurs cartes
  (portable avec la carte du processeur et une carte séparée, ou deux cartes), celle qui fait les calculs de l'IA
  (sous-titres, détourage, enlever un texte, suivi, cadrage). **Automatique** prend celle qui a le plus de mémoire
  vidéo ; **Processeur seulement** sert si une carte pose problème (plus lent). **Puissance de l'IA** : *Minimum*
  (processeur et carte graphique limités, environ deux fois plus lent, l'ordinateur reste utilisable), *Normal* (pleine
  vitesse, les autres logiciels passent d'abord) ou *Maximum* (le plus rapide, les autres logiciels peuvent ramer) ; ce
  choix vaut aussi pour Pixane Photo et change tout de suite, même pendant un calcul. Le choix vaut pour les calculs lancés
  ensuite.

## Importer des médias

- **Fichier > Importer des médias…** (Ctrl+I), le bouton **Importer…**, ou glisser des fichiers depuis l'Explorateur
  dans le panneau MÉDIAS, ou directement sur la ligne de temps.
- Vidéos : MP4, MKV, MOV, AVI, WebM, MTS, MPEG, WMV… ; sons : MP3, WAV, FLAC, M4A/AAC, Ogg, Opus, WMA, AIFF, AC3… ;
  images : JPG, PNG, BMP, TIFF, WebP ; animations **Lottie** (.json).
- On peut aussi ouvrir un fichier avec Pixane Video (clic droit > Ouvrir avec) : il arrive dans MÉDIAS.

### Animations Lottie

Une animation Lottie est un petit fichier `.json` qui décrit des formes et leurs mouvements (icônes animées, boutons
« abonne-toi », confettis, bandeaux, logos…) ; on en trouve beaucoup, par exemple sur LottieFiles, et After Effects sait
en fabriquer (module Bodymovin). Importez-la comme une vidéo et posez-la sur une piste **au-dessus** du montage : son
fond est **transparent** et elle reste nette à toutes les tailles (elle est dessinée à la taille du montage, entière et
centrée). Le clip dure une fois l'animation ; **rallongez-le** et elle se répète. Déplacez-la, agrandissez-la ou
tournez-la avec les effets (zoom, position, rotation), comme une vidéo.

Les formes, textes, masques, dégradés et tracés animés sont pris en charge ; certains effets propres à After Effects
(flous, particules, 3D) ne le sont pas.

### Packs Pixane

Un **pack** réunit des **LUT** (.cube), des **animations Lottie**, des **vidéos d'effets** (étincelles, fumée, poussière,
fuites de lumière… avec ou sans transparence), des images et des **modèles de titres**, en un seul fichier **.pixpack**
à partager. Pixane Video n'en livre aucun : chacun ajoute ceux qu'il a reçus ou crée les siens.

- **Fichier > Packs Pixane…** : **Ajouter un pack…** (ou glisser le fichier .pixpack / .zip dans la fenêtre). Le pack
  est copié dans `%LOCALAPPDATA%\Pixane\Pixane Video\packs` ; sa fiche montre son auteur, sa **licence** (à vérifier
  avant de s'en servir) et ce qu'il contient.
- **Animations et vidéos** : **Ajouter aux médias** (ou double-clic) les met dans MÉDIAS.
- **LUT** : bouton **LUT (.cube)…** de l'étalonnage : un menu propose les LUT de chaque pack.
- **Modèles de titres** : dans la fenêtre **Modèles de titres**, une catégorie au nom du pack.
- **Créer un pack…** : choisissez un dossier avec vos fichiers (sous-dossiers permis), donnez un nom, un auteur, une
  licence et une description : Pixane Video garde les fichiers qu'il reconnaît et écrit le .pixpack. Un modèle de
  titre enregistré (« Mes modèles ») se trouve dans `%LOCALAPPDATA%\Pixane\Pixane Video\modeles` : copiez son .json
  dans le dossier du pack.
- **Retirer** enlève le pack ; les clips qui utilisaient ses fichiers ne les trouvent plus.

### Les fichiers du projet

Le panneau **PROJET** montre le fichier du projet (`.pixvid`, avec une étoile s'il reste des changements à enregistrer)
et, dessous, **tous les fichiers** qu'il utilise : ceux de MÉDIAS et ceux de la ligne de temps.

- Chaque sorte de fichier a sa **couleur** (icône et colonne Type), comme sur la ligne de temps : **vidéo** dans la
  couleur d'accent, **son** en vert, **image** en turquoise.
- Colonnes : type, nombre d'utilisations sur la ligne de temps, durée, image, taille, date, dossier. Un clic sur un titre de
  colonne **trie** la liste ; les colonnes se déplacent et s'élargissent (le choix est gardé). Le total est en haut.
- **Double-clic** ou **glisser** : poser le fichier sur la ligne de temps.
- **Clic droit** : poser, **montrer sur la ligne de temps**, **afficher dans l'Explorateur**, retirer des médias.
- Un fichier effacé ou déplacé est en **rouge** (« introuvable »).

### Projets Pixane Motion (.pixmot)

Un projet **Pixane Motion** s'importe comme une vidéo (bouton **Importer…**, glisser-déposer, ou double-clic sur le
fichier). Pixane Video demande à Pixane Motion (il doit être installé) de **calculer** l'animation : une fenêtre
montre l'avancement, **Annuler** l'arrête. Le résultat (ProRes 4444) garde la **transparence** et le son : posé sur une
piste du dessus, il s'affiche par-dessus les autres clips. Le calcul est gardé dans le dossier de travail : réimporter
le même projet ne le refait pas.

Clic droit sur le média : **Ouvrir dans Pixane Motion** pour le modifier, puis **Mettre à jour depuis Pixane Motion**
pour recalculer et remplacer l'animation dans tous les clips du montage (durée nouvelle comprise ; Ctrl+Z l'annule).

**Réglages Pixane Motion (texte, couleurs, durée)…** (clic droit) : si la composition **publie des valeurs** (dans
Pixane Motion, bouton « Publier une valeur » d'un calque), on change ici son texte, ses couleurs ou ses nombres sans
ouvrir Pixane Motion, ainsi que sa **durée** : un même titre animé resservira pour chaque vidéo. Si le projet a un
début et une fin protégés, l'entrée et la sortie gardent leur vitesse et seul le milieu s'étire ; sinon, plus long,
il reste sur sa dernière image. **Valeurs d'origine** reprend celles du projet.

**Montage > Titres de Pixane Motion…** : les titres enregistrés dans Pixane Motion comme modèles (Fichier > Enregistrer
comme modèle de titre pour Pixane Video), en vignettes. Un double-clic ouvre la fenêtre de réglage du titre, puis
**Ajouter** le pose à la tête de lecture, sur une piste vidéo libre au-dessus de la vidéo.

- **Aperçu animé** : cliquez dessus pour revoir l'animation.
- **Textes** : si le modèle a des champs « Artiste », « Titre » ou « Année », ils sont remplis d'après le nom de la vidéo
  sous la tête de lecture (« Artiste - Titre (2015) »).
- **Options**, gardées pour la prochaine fois : **logo** ou image, police, couleurs, tailles… selon ce que publie le modèle.
- **Modifier un titre déjà posé** : double-clic sur lui dans la ligne de temps, ou **Modifier le texte, les couleurs…**
  dans PROPRIÉTÉS. Seul ce titre change ; Ctrl+Z l'annule.
- **Ajouter un modèle…** prend un fichier .pixmot reçu ou téléchargé ; **Enregistrer une copie…** en fait un seul fichier à
  donner, images comprises ; **Enlever** le retire de la liste. **Ouvrir le dossier** montre où ils sont rangés.

Le titre est calculé **à la taille du montage** (4K, 2K, vertical, taille libre…) : il reste net, et il est recalculé si vous
changez la taille du montage. En 4K, ce calcul est plus long. Un titre posé avec une version plus ancienne : **Mettre à jour
depuis Pixane Motion** (clic droit dans MÉDIAS).

Le projet retient les réglages : si le dossier de travail a été vidé, les titres sont recalculés à l'ouverture (Pixane
Motion et le modèle doivent être là).

## Poser un média sur la ligne de temps

- **Glisser** le média depuis MÉDIAS sur la ligne de temps : il se pose sur la piste et à l'endroit visés (sa
  place est montrée pendant le glissement ; il s'aimante aux bords des clips et à la tête de lecture).
- **Glisser des fichiers directement depuis l'Explorateur de Windows** sur la ligne de temps : ils s'ajoutent à MÉDIAS et se posent
  à l'endroit visé. Plusieurs fichiers : l'un après l'autre, dans l'ordre de leurs noms. Une vidéo ou une image va
  sur une piste vidéo, un son sur une piste audio, même si vous visez l'autre. Un seul **Ctrl+Z** enlève tout ce qui vient d'être
  posé. Comme depuis MÉDIAS, un clip déjà présent à cet endroit est recouvert. Vos fichiers restent où ils sont.
- Ou : **double-clic** sur la vignette, le bouton **Sur la ligne de temps**, ou clic droit > **Poser sur la ligne
  de temps** : le média se place à la fin de la piste V1 (un son : à la fin de A1).
- Une image fixe dure 5 secondes.
- Le **premier clip vidéo** décide de la taille de l'image et de la cadence du montage (affichées en bas à droite).
- Une vidéo ou une image **d'une autre taille** que le montage : Pixane Video demande quoi faire (une seule fois si
  plusieurs fichiers sont posés ensemble) :
  - **Ajuster à l'image** : agrandie ou rétrécie pour être vue en entier ; bandes si les proportions sont différentes ;
  - **Remplir l'image** : pas de bandes, les bords qui dépassent sont coupés ;
  - **Taille d'origine** : un pixel du fichier = un pixel du montage (une petite vidéo reste petite, une grande dépasse).

  **Ne plus demander** garde la réponse (modifiable dans **Préférences > Montage**). Pour un clip déjà posé : **clic
  droit > Taille dans le montage**, ou **Taille** dans les propriétés. Le fichier n'est jamais modifié et le zoom
  repart toujours de l'image d'origine (une vidéo 4K zoomée dans un montage 1080p reste nette) ; une vidéo plus petite
  que le montage, agrandie, est un peu moins nette.

## Lire et se déplacer

| Action | Touche |
|---|---|
| Lecture / pause | Espace |
| Lire en arrière / arrêter / lire en avant (plus vite à chaque appui : 2×, 4×, 8×) | J / K / L |
| Image précédente / suivante (gardée enfoncée : de plus en plus vite) | ← / → |
| Une seconde en arrière / en avant | Maj+← / Maj+→ |
| Début / fin du montage | Début / Fin, ou ↑ / ↓ |
| Zoom avant / arrière sur la ligne de temps (autour de la souris) | Alt + molette, Ctrl++ / Ctrl+- |
| Faire défiler la ligne de temps (gauche / droite) | Molette |
| Monter / descendre dans les pistes | Maj + molette |
| Voir tout le montage | Ctrl+0 |
| Aperçu agrandi : plein écran ou fenêtre à part (voir Préférences) ; Échap pour revenir | F11, double-clic sur l'aperçu |
| Zoom dans l'aperçu ; déplacer l'image agrandie | Roulette ; glisser |

Cliquer ou glisser sur la ligne de temps déplace la tête de lecture.
**Taper un temps** : cliquer sur le temps sous l'aperçu, écrire puis **Entrée** (**Échap** pour annuler). Les parties
se lisent depuis la droite (image, secondes, minutes, heures) : « 1:20:05 » = 1 min 20 s, image 5 ; des chiffres
seuls se lisent par deux (« 1000 » = 10 s) ; « +2:00 » ou « -10 » : par rapport à la position actuelle.

## Monter : couper, déplacer, rogner

- **Choisir un clip** : clic dessus (il devient plus foncé, avec un bord épais). Le clic choisit aussi sa **piste** :
  son nom passe en couleur d'accent (les titres ajoutés y vont, voir « Titres »). Un clic dans le vide d'une piste
  ou sur son nom la choisit aussi.
- **Plusieurs clips** : **Ctrl + clic** ou **Maj + clic** ajoute un clip à la sélection (ou l'en retire). **Suppr**
  les supprime tous (une seule annulation) ; glisser l'un d'eux les **déplace ensemble** (même décalage de temps et
  de pistes). Un clic simple sur un autre clip, ou dans le vide, arrête la sélection multiple.
- **Couper** à la tête de lecture : **Ctrl+K** ou **S**, ou le bouton ciseaux. Le clip sous la tête de lecture est
  coupé en deux morceaux indépendants.
- **Déplacer** : glisser le clip. À sa nouvelle place, il **écrase** ce qui s'y trouvait (le clip touché est
  raccourci ou coupé). Sa place d'origine est montrée en pointillé pendant le glissement.
- **Dupliquer** : **Alt + glisser** le clip. Une copie (avec son image ou son son lié, ses effets et ses réglages) est
  posée là où on lâche ; l'original reste à sa place. Appuyez sur Alt pendant le glissement (le curseur montre un +).
- **Rogner** : approcher la souris d'un bord du clip (le curseur devient ↔), puis glisser. On ne peut pas aller
  au-delà du début ou de la fin du fichier, ni sur le clip voisin.
- **Magnétisme** (bouton aimant, touche **N**) : en glissant, les bords s'aimantent au début du montage, à la tête
  de lecture et aux bords des autres clips (un trait pointillé montre le repère atteint).
- **Supprimer** le clip choisi : **Suppr** (laisse un espace vide) ; **Maj+Suppr** : supprimer et refermer
  l'espace (les clips suivants reculent, avec leur image ou leur son lié ; rien n'est écrasé : si un autre clip est
  dans le chemin, l'espace n'est refermé qu'en partie).
- **Copier / coller** : **Ctrl+C** copie le clip choisi (avec son image ou son son lié) ; **Ctrl+V** le colle à la
  tête de lecture, sur les mêmes pistes (il écrase ce qui s'y trouve).
- **Coller les effets** (**Ctrl+Alt+V**, ou clic droit sur un clip) : le clip choisi reçoit les effets (couleurs,
  recadrage, zoom, détourage…), le volume et les fondus du clip copié.
- **Annuler / Rétablir** : **Ctrl+Z** / **Ctrl+Y** (ou Ctrl+Maj+Z). Le menu Édition indique ce qui sera annulé.
- **Projet fermé par erreur** : après **Fermer le projet**, **Nouveau projet** ou l'ouverture d'un autre projet, Ctrl+Z
  (quand il n'y a plus rien à annuler) **rouvre le projet fermé** tel qu'il était, même ses changements pas enregistrés ;
  les Ctrl+Z suivants continuent dans son propre historique. Les 5 derniers projets fermés sont gardés, jusqu'à la
  fermeture de Pixane Video.

## Les outils de la souris (au-dessus des pistes)

La barre **Outil** au-dessus des pistes change ce que fait la souris sur la ligne de temps (aussi dans **Édition >
Outil de la souris**) :

| Outil | Touche | Ce qu'il fait |
|---|---|---|
| **Sélection** | V | L'outil habituel : choisir, déplacer, rogner les clips. |
| **Rasoir** | R | Un clic coupe le clip à cet endroit (un trait rouge montre où). **Maj + clic** : toutes les pistes. |
| **Rogner et décaler** | D | Glisser un bord : le clip est rogné et **la suite de la piste avance ou recule** d'autant, sans laisser de trou (le clip garde son début). |
| **Déplacer une coupe** | X | Glisser la coupe entre deux clips qui se touchent : l'un s'allonge, l'autre raccourcit, rien d'autre ne bouge. |
| **Glisser le contenu** | G | Glisser un clip : il reste à sa place et garde sa durée, mais on y voit **un autre passage** du fichier (plus tôt ou plus tard). |
| **Tout ce qui suit** | A | Glisser : **tout ce qui commence après le clic** se déplace d'un coup, sur toutes les pistes (Maj : une seule piste) ; pratique pour faire de la place. |
| **Texte** | T | Un clic sur la ligne de temps pose un **titre** à cet endroit. |

**Verrouiller une piste** : le **cadenas** dans l'en-tête de la piste. Une piste verrouillée est hachurée ; ses clips
ne peuvent plus être déplacés, rognés, coupés, ni changés (on peut encore les choisir pour lire leurs réglages). Un
clip lié (image et son) est protégé dès qu'une de ses deux pistes est verrouillée. Le verrou est gardé dans le projet.

## Le menu du clic droit sur un clip

Clic droit sur un clip de la ligne de temps :

- **Couper** (le clip va dans le presse-papiers et quitte la ligne de temps), **Copier**, **Coller les effets**,
  **Retirer les effets** (couleurs, cadre, recadrage… remis à zéro ; la taille dans le montage reste), **Supprimer
  (laisser l'espace)**, **Supprimer et refermer l'espace**.
- **Ouvrir le fichier d'origine** (dans le lecteur de Windows), **Afficher dans l'Explorateur**, **Montrer dans
  MÉDIAS**, **Renommer…** (le nom affiché sur la ligne de temps ; le fichier ne change pas).
- **Pixane Photo** (le logiciel de retouche de la Suite, s'il est installé) : sur une photo, **Ouvrir dans Pixane
  Photo** (aussi dans le clic droit de **MÉDIAS**) ; sur une vidéo, **Envoyer l'image affichée à Pixane Photo** :
  l'image sous la tête de lecture, en pleine taille, est enregistrée en PNG dans le dossier des exportations, puis
  ouverte dans Pixane Photo. Une fois retouchée et enregistrée, importez-la pour la poser sur la ligne de temps.
- **Informations sur le fichier…** (aussi dans le clic droit de **MÉDIAS** et de **PROJET**) : tout ce que l'on sait du
  fichier, rangé par parties. **Général** : taille, format, durée, débit total, dates, titre, artiste, appareil qui a
  filmé, logiciel qui l'a créé. **Vidéo** : codec, profil et niveau, taille de l'image, format d'image, images par
  seconde (fixes ou variables), débit, profondeur (8 ou 10 bits), échantillonnage des couleurs (4:2:0…), plage,
  couleurs et HDR, balayage, rotation, transparence. **Son** (une partie par piste) : codec, canaux, fréquence,
  profondeur, débit, langue. **Sous-titres** et **chapitres** s'il y en a. **Copier** met tout le texte (ou seulement
  les lignes choisies) dans le presse-papiers, pratique pour demander de l'aide ; **Enregistrer…** en fait un fichier
  .txt.
- **Clip activé** : décoché, le clip reste à sa place mais on ne le voit ni ne l'entend (il est grisé) ; pratique pour
  comparer avec et sans. **Délier l'image et le son**. **Couleur** : 8 couleurs pour ranger ses clips (une couleur
  par caméra, par personne…), ou la couleur de son genre.
- **Couper ici**, **Vitesse et durée…** (vitesse en %, nouvelle durée affichée, marche arrière), **Couper aux
  changements de plan…** (le clip est coupé à chaque changement de plan, trouvé tout seul), **Image figée** (tout le
  clip, ou à partir d'ici jusqu'à la fin du clip), **Taille dans le montage**.
- **Son** : **Volume…** (en dB), volume à 0 dB, **Égaliser le volume…**, **Canaux** (stéréo, gauche seul ou droite seul
  sur les deux côtés, mono : utile pour un micro branché d'un seul côté), **Réduire le bruit de fond**, **Voix et
  musique (IA)**, marqueurs sur le rythme, visualiseur audio.
- **Convertir en HDR…** (vidéo ou photo normale ; coché si c'est déjà fait) : voir « Convertir en HDR » ci-dessous.
- **Enlever un texte ou un élément (IA)**.

### Convertir en HDR

Pour qu'un clip normal profite d'un écran ou d'une télé HDR : les reflets, les lampes et le ciel deviennent plus lumineux.

1. Choisissez un ou plusieurs clips, puis clic droit > **Convertir en HDR…** (ou menu Montage).
2. Choisissez l'**intensité** : **Douce** (petits points les plus clairs à 400 nits), **Normale** (600) ou **Forte** (1000).
   Un blanc normal vaut 203 nits. **Toutes les vidéos et photos normales du montage** convertit tout d'un coup.
3. Dans **Exporter**, choisissez **YouTube HDR** ou **Télé HDR**, ou gardez **HDR10, clips convertis** à la ligne **Lumière
   et couleurs**.

Les ombres et les tons moyens restent en place, une grande surface claire (mur, neige) est moins poussée pour ne pas
éblouir, et les ciels sont calculés sans créer de bandes. **Ce n'est pas du vrai HDR filmé** : un blanc brûlé devient plus
lumineux, ses détails ne reviennent pas. Des sous-titres blancs gravés dans l'image deviennent eux aussi plus lumineux.
**L'aperçu ne change pas**, et une exportation **Normal (SDR)** non plus : le résultat se juge sur un écran HDR. Pour revenir
en arrière : même menu, **Remettre en normal** (ou **Retirer les effets**). Un élément fusionné se convertit avant la fusion.

## Marqueurs et chapitres

- **M** pose un marqueur (petit drapeau dans la règle) à la tête de lecture. **Double-clic** sur le drapeau : lui
  donner un nom et une couleur, ou le supprimer. Glisser le drapeau le déplace (il s'aimante comme les clips) ; un
  clic y amène la tête de lecture.
- **Maj+M** / **Ctrl+Maj+M** : aller au marqueur suivant / précédent. Clic droit dans la règle : ajouter un marqueur
  ici, supprimer tous les marqueurs.
- **Montage > Marqueurs > Copier les chapitres pour YouTube** : copie la liste « 0:00 Nom » des marqueurs, à coller
  dans la description de la vidéo (YouTube en fait des chapitres).
- Les bords des clips s'aimantent aux marqueurs : pratique pour caler les coupes sur la musique.
- **Rythme de la musique** : clic droit sur un clip de son ou de vidéo > **Marqueurs sur le rythme de la
  musique…** (ou Montage > Marqueurs). Pixane Video écoute la musique du clip, trouve son tempo (affiché en bas)
  et pose un marqueur sur chaque temps, un temps sur deux ou un par mesure (les premiers temps des mesures en
  rouge). Il suffit ensuite de glisser les clips : leurs bords s'aimantent aux temps. Marche le mieux avec une
  musique au rythme bien marqué ; un marqueur mal placé se glisse ou se supprime.
- Vignettes : les clips vidéo et les photos montrent de petites images du fichier quand la piste est assez haute
  (calculées en arrière-plan la première fois).

## Pistes, image et son

- La ligne de temps a des **pistes vidéo** (V1, V2…, la plus haute passe devant) et des **pistes audio** (A1,
  A2…, en vert ; leurs sons s'additionnent).
- Une vidéo avec du son donne **deux clips liés** : l'image sur une piste vidéo, le son sur la piste audio de même
  numéro (V2 → A2). Ils se déplacent, se rognent, se coupent et se suppriment ensemble.
- Un clip **coupé en deux par un passage posé dessus** donne deux morceaux indépendants, chacun avec son propre son, comme au
  rasoir. Si le passage n'a pas de son, le son d'origine continue dessous et les deux morceaux y restent liés.
- **Délier** (Ctrl+L, menu Montage ou clic droit sur le clip) : l'image et le son deviennent indépendants, par
  exemple pour garder le son d'une vidéo et mettre une autre image dessus.
- **Lier les clips choisis** (Ctrl+Maj+L, menu Montage ou clic droit) : choisir plusieurs clips avec **Ctrl + clic**
  (par exemple une vidéo et une musique, ou une image et son son décalé), puis les lier : ils se déplacent, se coupent,
  se rognent, se copient et se suppriment ensemble, en gardant leur décalage. Ctrl+L les délie.
- **Choisir toute une piste** : clic droit sur la piste (ou sur son nom), **Choisir tous les clips de la piste**.
- **Fusionner les clips choisis** (Ctrl+G, menu Montage ou clic droit ; ou clic droit sur la piste, **Fusionner tous les
  clips de la piste**) : les clips d'une même piste, espaces et transitions compris, deviennent **un seul élément**. Il se
  déplace, se coupe, se rogne, se copie, et reçoit fondus, transitions et effets d'un bloc (par exemple tout agrandir ou
  tout rendre transparent). Le son lié est fusionné en même temps sur sa piste ; un clip placé entre deux clips choisis
  est pris aussi. Les pointillés montrent les clips qui sont dedans.
- **Défusionner** (Ctrl+Maj+G) : les clips d'origine reviennent, avec leurs réglages, coupés comme l'élément l'a été. Les
  effets posés sur l'élément entier sont retirés. La vitesse, l'image figée, le détourage, le texte enlevé et la séparation
  de la voix se règlent sur les clips d'origine, avant de fusionner.
- Une vidéo ou une image ne va que sur une piste vidéo, un son (MP3, WAV…) que sur une piste audio.
- **Ajouter / supprimer une piste** : clic droit sur la ligne de temps, ou **Montage > Ajouter une piste vidéo /
  audio**. Il reste toujours au moins une piste vidéo et une piste audio.
- **Œil** à côté du nom d'une piste vidéo : la masquer ; **haut-parleur** d'une piste audio : couper son son.
- **Hauteur des pistes** (clic droit sur la ligne de temps, ou menu Affichage) : petite, moyenne ou grande ; ou
  **Ctrl + molette** pour la régler finement. S'il y a trop de pistes, une barre de défilement apparaît à droite
  (**Maj + molette** pour monter / descendre).

## Le son : volume, forme d'onde, niveau

- Les clips de son montrent leur **forme d'onde** (calculée la première fois en arrière-plan, puis gardée dans le
  dossier de travail) et une **ligne jaune : le volume**.
- **Volume d'un clip** : choisir le clip de son, puis dans PROPRIÉTÉS > VOLUME, le curseur ou la case (de muet à
  +12 dB ; **0 dB** = volume d'origine, −6 dB = moitié). Ou bien, sur la ligne de temps, **glisser la ligne jaune**
  vers le haut ou le bas.
- **Volume qui change dans le temps** (baisser la musique pendant qu'on parle, faire monter un son…) :
  **Ctrl + clic** sur la ligne jaune pose un point ; on le **glisse** pour régler son moment et son niveau. Entre deux
  points, le volume passe doucement de l'un à l'autre. **Clic droit** sur un point : le retirer ; clic droit sur le
  clip : « Retirer tous les points de volume » ou « Volume à 0 dB ».
- Avec des points, le réglage de PROPRIÉTÉS monte ou baisse **toute la ligne** d'un coup.
- **Indicateur de niveau** à droite de l'aperçu : pendant la lecture, deux barres (gauche, droite) montrent le niveau
  du son. Vert : bien ; jaune : fort ; **rouge : trop fort**, le son risque de saturer (baisser le volume).
- Une vidéo et son son étant liés, le volume se règle sur le **clip de son** (piste A).

### Effets du son : écho, salle, téléphone…

Choisir un **clip de son**, puis PROPRIÉTÉS > **EFFETS AJOUTÉS** > **Ajouter un effet…** : écho, salle
(réverbération), téléphone, vieille radio, graves, aigus, basses profondes, clarté, moins de sifflantes,
compresseur, stéréo élargie, chorus, flanger, phaser, trémolo, vibrato, son qui tourne (gauche-droite), son abîmé.
Chaque effet a ses réglages ; on peut en mettre plusieurs, les décocher pour écouter sans, changer leur ordre ou
les retirer, comme les effets de l'image.

**Égaliser le volume** (même volume perçu partout, norme EBU R128) :

- **Montage > Égaliser le volume…** : tous les sons des pistes audio non coupées ; ou clic droit sur un clip >
  **Égaliser le volume…** : ce clip seulement (et son son lié).
- Choisir le volume voulu : **-14 LUFS** (YouTube, Instagram, TikTok, Spotify : conseillé), **-16 LUFS** (podcasts,
  Apple Music) ou **-23 LUFS** (télévision).
- Pixane Video mesure le volume **perçu** de chaque clip (comme l'oreille, pas seulement les pics), puis règle son
  volume : une musique trop forte est baissée, une voix trop faible est montée.
- Un son n'est jamais monté au point de **saturer** : sa crête reste sous -1 dB. S'il ne peut pas atteindre le volume
  voulu, il est monté au plus fort possible (un message le dit).
- Le réglage se voit dans **PROPRIÉTÉS > Volume** (les points de volume suivent) ; **Annuler** remet tout d'un coup.
- Pour une voix et une musique ensemble, égalisez d'abord, puis baissez la musique de quelques dB.

**Volume final à l'exportation** (même volume d'une vidéo à l'autre) :

- Dans **Exporter**, partie **SON**, **Volume final** : **-14 LUFS** (conseillé : Internet, téléphone, télé),
  **-16 LUFS** (podcasts), **-23 LUFS** (norme de la télévision, plus faible) ou **Tel quel**.
- Avant d'écrire le fichier, Pixane Video écoute le son final (tous les sons mélangés, avec les volumes et les fondus),
  le mesure comme l'oreille (norme EBU R128), puis le monte ou le baisse d'un coup pour avoir ce volume. La première
  moitié de la barre de progression, c'est cette écoute.
- Résultat : toutes vos vidéos exportées avec le même choix sonnent aussi fort les unes que les autres, dans Chrome,
  sur un téléphone ou sur la télé. Le son ne sature jamais (crête sous -1 dB) ; les écarts à l'intérieur de la vidéo
  (passage calme, passage fort) restent.
- **Égaliser le volume** (ci-dessus) règle les clips entre eux pendant le montage ; le **volume final** règle le
  résultat. Les deux vont bien ensemble.

**Baisser la musique sous la voix** (ducking) :

- **Montage > Baisser la musique sous la voix…** : choisir la piste de la **voix** (par exemple A1, le son de la
  vidéo) et celle de la **musique**, de combien baisser (12 dB conseillé : la musique reste audible) et la
  **remontée** (temps pour que la musique revienne après la voix).
- Pixane Video trouve les moments où l'on entend la voix (les courts silences entre deux phrases sont comblés), puis
  pose des **points de volume** sur la musique : elle descend juste avant la voix et remonte doucement après.
- Les points se voient et se retouchent sur la ligne de temps ; **Annuler** les retire tous d'un coup. Le volume
  déjà réglé de la musique (et ses points) est gardé : la baisse s'y ajoute.
- Pour une voix enregistrée avec de la musique (chanson, vidéo avec fond sonore), séparez d'abord la voix (**Voix
  et musique (IA)**).

## Vitesse : ralenti, accéléré, marche arrière, image figée

- Choisir un clip vidéo (ou de son), puis dans PROPRIÉTÉS > VITESSE : la case en % (de 10 % à 1000 %) ou les
  boutons **25 %, 50 %, 100 %, 200 %, 400 %**. 50 % = ralenti (le clip dure deux fois plus longtemps), 200 % =
  accéléré. **Marche arrière** : le passage est lu à l'envers.
- L'image et le son liés changent ensemble. Le son ralenti devient plus grave, accéléré plus aigu (on peut le
  délier puis le couper ou le baisser).
- Un clip ralenti s'allonge jusqu'au clip suivant de sa piste, pas plus loin : rogner ou déplacer le suivant pour
  lui faire de la place, puis rallonger le clip ralenti par son bord droit.
- Sur la ligne de temps, la vitesse est rappelée devant le nom du clip (« 50 % · … », « ◀ » pour la marche
  arrière).
- **Image figée** (Montage > Figer l'image, **Maj+F**, ou clic droit > « Figer l'image ici ») : à partir de la tête
  de lecture, le clip montre une seule image, celle de cet instant ; le son continue. Le clip figé se rallonge ou se
  raccourcit comme une photo.

## Effets : couleurs, recadrage, zoom, rotation

Choisir un clip vidéo ou une photo, puis PROPRIÉTÉS > EFFETS (un clip avec des effets porte « fx » devant son nom) :

- **Luminosité, Contraste, Température** (plus chaud / plus froid) de −100 à 100 ; **Saturation** de 0 % (noir et
  blanc) à 200 % (couleurs vives).
- **Recadrer** : retirer les bords gauche (G), droit (D), haut (H), bas (B), en % ; ils deviennent transparents
  (on voit la piste du dessous, ou du noir).
- **Zoom** (100 % = taille normale), **Position** X / Y (décalage en % de l'image), **Rotation** en degrés. Ce qui
  sort du cadre est transparent. Les réglages acceptent les **nombres à virgule** (par exemple 12,5 %).
- **Retourner** : **de gauche à droite** (miroir) et / ou **de haut en bas** (tête en bas).
- **Mouvement (Ken Burns)** : le zoom et la position ci-dessus sont ceux du **début** du clip ; régler ceux de la
  **fin** : l'image glisse doucement de l'un à l'autre (idéal pour animer des photos).
- **Opacité** : 100 % = normal, 0 % = invisible (on voit la piste du dessous).
- **Fusion** : comment le clip se mélange aux pistes du dessous. **Écran** ou **Addition** : une vidéo de feu,
  d'étincelles, de fumée, de neige ou de « fuite de lumière » filmée **sur fond noir** se pose sans le noir (posez-la sur
  une piste au-dessus) ; **Produit** enlève le blanc (dessin, papier, texture) ; **Incrustation**, **Lumière douce**,
  **Lumière crue** : textures et contraste ; **Éclaircir**, **Assombrir**, **Différence**. L'opacité dose l'effet.
- **Flou**, **Netteté** (détails plus marqués), **Vignette** (bords assombris), **Grain** (grain de film qui bouge),
  **Glitch** (couleurs séparées et bandes qui sautent par moments) : de 0 à 100. Avec des images clés, un flou peut
  par exemple arriver ou partir doucement.
- **Réduire le bruit** (0 à 100) : enlève le bruit de l'image, ce grain qui fourmille dans les vidéos filmées le soir
  ou dans une pièce sombre (téléphone, petite caméra), et les petits défauts de compression. De 20 à 40 suffit
  souvent ; trop fort, l'image devient lisse comme de la cire. Le calcul se fait image par image, avant les autres
  effets.
- **Retirer les effets** remet tout à zéro (sauf la taille dans le montage). Les retouches successives d'un même clip s'annulent en une fois.

### Effets ajoutés : lueur, VHS, tourbillon…

PROPRIÉTÉS > **EFFETS AJOUTÉS** > **Ajouter un effet…** : une galerie montre chaque effet **sur l'image du clip**
(recherche et catégories). Double-clic, ou **Ajouter**. On peut en empiler plusieurs : ils s'appliquent de haut en
bas (▲ ▼ pour changer l'ordre, la case devant le nom pour le couper un moment, la poubelle pour le retirer). Chaque
effet a ses curseurs.

- **Lumière** : Lueur (les parties claires rayonnent), Diffusion douce, Fuite de lumière (taches colorées qui glissent
  sur les bords), Rayons de lumière (depuis un point choisi), Halo d'objectif.
- **Flou** : Flou de mouvement (dans une direction), Flou radial (zoom), Flou tournant, Effet maquette (tilt-shift).
- **Déformation** : Vagues, Ondulation (goutte d'eau), Tourbillon, Objectif fisheye (bombé ou creusé), Miroir,
  Kaléidoscope, Caméra qui tremble, Air chaud (mirage).
- **Style** : Pixeliser, Demi-teinte (points d'imprimerie), Bande dessinée, Dessin au crayon, Postériser, Relief,
  Contours néon, Peinture à l'huile.
- **Rétro** : Cassette VHS, Vieux film (sépia, rayures, poussières), Vieil écran de télé, Couleurs décalées (RVB),
  Duotone, Noir et blanc argentique (avec le filtre de couleur des photographes).

Les effets qui bougent (fuite de lumière, vagues, VHS, vieux film, caméra qui tremble…) changent à chaque image, à la
lecture comme à l'exportation. **Retirer les effets** retire aussi les effets ajoutés.

#### Plugins OpenFX (effets d'autres éditeurs)

Pixane Video sait utiliser les **plugins OpenFX** : des effets vendus ou offerts par d'autres éditeurs (fichiers
`.ofx.bundle`), les mêmes que dans d'autres logiciels de montage. Pour les ajouter :

1. Installez le plugin avec son installateur (il se met en général dans `C:\Program Files\Common Files\OFX\Plugins`),
   ou copiez son dossier `.ofx.bundle` dans le dossier **Plugins OpenFX** choisi dans **Édition > Préférences >
   Dossiers** (de base : `%LOCALAPPDATA%\Pixane\Plugins OpenFX`, pas besoin d'être administrateur).
2. Relancez Pixane Video.
3. **Ajouter un effet…** : les plugins sont dans la catégorie **Plugins OpenFX**, avec leur aperçu sur l'image du clip.
   Ils s'empilent comme les autres effets ; leurs réglages (curseurs, cases, listes, couleurs) s'affichent sous leur nom.

Ils s'appliquent aussi à l'exportation. Si un projet utilise un plugin qui n'est plus installé, l'effet reste dans la
liste avec le message « Plugin OpenFX introuvable » : le clip est montré sans lui. Limites : seuls les plugins
« filtre » (une image en entrée) sont proposés ; leurs fenêtres de réglage spéciales et les dessins sur l'image ne sont
pas encore pris en charge. Chaque plugin garde la licence de son éditeur.

### Images clés : un réglage qui change au fil du clip

Chaque réglage d'EFFETS (couleurs, recadrage, zoom, position, rotation, opacité, flou, netteté, vignette, grain,
glitch) a un petit losange ◇ à droite, et aussi chaque réglage à curseur des **effets ajoutés** (lueur, VHS,
postériser, tourbillon…).

1. Placez la tête de lecture dans le clip, réglez la valeur, cliquez sur le losange : il devient plein ◆ (une
   **image clé**).
2. Déplacez la tête de lecture, changez la valeur : une nouvelle image clé est posée toute seule.
3. Entre deux images clés, la valeur glisse de l'une à l'autre. Le losange est jaune quand le réglage est animé ; les
   images clés se voient en petits losanges jaunes en bas du clip, sur la ligne de temps.

- **◀◆ / ◆▶** (ou **Alt+←** / **Alt+→**, menu Montage) : aller à l'image clé précédente / suivante (points de volume
  compris).
- **Passage** : comment la valeur va vers l'image clé suivante : **Régulière**, **Douce** (part et arrive en
  douceur), **Qui accélère**, **Qui ralentit**, **Par saut** (garde la valeur, puis change d'un coup).
- Cliquer sur un losange plein retire cette image clé ; sans image clé, le réglage redevient fixe.
- Les images clés d'un effet ajouté le suivent quand on le monte ou le descend dans la liste, et partent avec lui
  quand on le retire.
- Les images clés de zoom et de position remplacent le **Mouvement (Ken Burns)**. Elles suivent les images du
  fichier : elles restent à leur place quand on coupe ou rogne le clip.

## Placer, agrandir et recadrer à la souris

Choisissez un clip sur la ligne de temps (vidéo, photo, titre, bandeau, particules…) et mettez la tête de lecture
dessus : un **cadre avec des poignées** l'entoure dans l'aperçu (pas pendant la lecture).

- **Glisser l'intérieur du cadre** : le clip se déplace où vous voulez (il s'aimante au centre). Pour un titre ou un
  bandeau, cela affine sa place en plus des 9 positions de la grille.
- **Tirer un coin** : le clip s'agrandit ou se réduit depuis son centre.
- **Tirer la poignée du milieu d'un bord** (gauche, droite, haut ou bas) : ce bord est **recadré**, l'image reste en
  place.
- **Bouton Recadrer** (à droite sous l'aperçu) : les coins recadrent aussi, la partie retirée est montrée assombrie, et
  l'image ne peut plus être déplacée par erreur. Rappuyez sur le bouton pour revenir au déplacement.
- **Clic droit sur le cadre** : remettre le clip à sa place (taille et position d'origine), enlever le recadrage.

Les valeurs vont dans PROPRIÉTÉS > EFFETS (Zoom, Position X / Y, Recadrer) ; Annuler (Ctrl+Z) défait un glisser en une
fois. Un clip avec un mouvement animé (Ken Burns, images clés) se règle dans PROPRIÉTÉS.

## Multicaméra (plusieurs caméras calées par le son)

Un concert, un mariage, une interview filmés en même temps par plusieurs caméras ou téléphones : importez les vidéos
dans MÉDIAS, placez la tête de lecture où le passage doit commencer, puis **Montage > Multicaméra (caler par le
son)…**. Cochez les prises (glissez-les dans la liste pour choisir leur numéro) et le **son gardé** (celui de la
meilleure caméra).

Pixane Video écoute le son de chaque prise et les **cale entre elles** à 1/100 de seconde près : chaque caméra est
posée sur sa propre piste (cachée), son son sur sa propre piste (coupée, sauf le son gardé : on peut en réactiver une
autre). Au-dessus, la **piste du résultat** montre une seule caméra à la fois ; elle commence avec la caméra du son
gardé.

Lancez la lecture et appuyez sur les touches **1 à 9** : le résultat passe à cette caméra à partir de la tête de
lecture, jusqu'au changement suivant. Le **panneau des caméras** (Montage > Panneau des caméras, ouvert tout seul)
montre l'image de chaque caméra au même moment ; la caméra montrée est encadrée en rouge ; un clic la choisit. On
peut revenir en arrière et changer un passage : seul ce passage change. Chaque changement s'annule (Ctrl+Z). Les
morceaux du résultat sont des clips ordinaires : on peut ensuite les rogner, y mettre des transitions ou des effets.

Si le calage d'une prise est peu sûr (pas de son, beaucoup de bruit), un message le dit : vérifiez-la et déplacez-la à
la main sur sa piste.

## Aperçu calculé (lecture fluide)

Quand un passage demande beaucoup de calcul (effets, étalonnage, titres, transitions, plusieurs vidéos l'une sur
l'autre, ralenti…), la lecture peut sauter des images. **Montage > Calculer l'aperçu des passages chargés** les
calcule en tâche de fond (sans gêner le travail) : un **trait orange** sous la règle montre un passage chargé à
calculer, un **trait vert** un passage prêt, lu tout seul et parfaitement fluide.

Il est **coché d'origine** : le calcul se fait tout seul, après les copies allégées, et une pastille dans la barre
d'état montre ce qui reste. Décoché, Pixane Video s'en souvient. Une fois coché, le calcul reprend tout seul après chaque modification (quelques secondes après la dernière retouche,
quand la lecture est arrêtée). Seuls les passages modifiés sont refaits ; **Annuler** retrouve aussitôt ce qui avait
déjà été calculé. L'aperçu calculé suit la **qualité de la lecture** (voir plus bas) : en **Pleine**, il a
la taille du montage ; en **Automatique**, il est plus petit que l'image finale et part des
**copies allégées** quand elles sont prêtes, ce qui le rend plusieurs fois plus rapide avec des vidéos 4K. L'exportation,
elle, calcule toujours tout en pleine qualité, avec les originaux. **Montage > Effacer l'aperçu calculé** libère la place (les fichiers sont
dans le dossier de travail).

## Format vertical ou carré (recadrage automatique)

**Montage > Format du montage et recadrage automatique…** : choisissez **Vertical 9:16** (TikTok, Reels, Shorts,
stories), **Carré 1:1**, **Portrait 4:5** ou **Paysage 16:9**. Le petit côté de l'image est gardé (par exemple
1080 × 1920 pour un montage en 1920 × 1080).

Avec **Recadrer chaque clip sur son sujet (IA)**, chaque vidéo et chaque image remplit la nouvelle image et le cadre
**suit les personnes** (sans personne : ce qui bouge). Comme un cadreur, il reste immobile tant qu'elles restent au
centre, glisse doucement quand elles se déplacent, et saute directement au bon endroit à chaque changement de plan.
L'analyse se fait une fois par fichier (quelques secondes par minute de vidéo, par la carte graphique).

Le résultat est fait d'**images clés** sur la position (X ou Y) : on peut les retoucher dans PROPRIÉTÉS. Les titres
ne changent pas. Pour revenir, rouvrez la fenêtre et choisissez l'ancien format (les images clés du recadrage
s'annulent avec Ctrl + Z).

## Fond vert et masque

Section **FOND VERT ET MASQUE** des PROPRIÉTÉS d'un clip vidéo ou d'une image.

**Enlever le fond vert (ou d'une autre couleur)** : le fond uni filmé derrière la personne devient transparent ; posez
le clip sur une piste **au-dessus** du nouveau fond (vidéo, image, titre). La couleur du fond est cherchée toute seule
dans l'image ; **Trouver** la cherche à nouveau sous la tête de lecture, et un clic sur la couleur permet de la
choisir. **Tolérance** : à monter si des morceaux du fond restent, à baisser si la personne devient transparente.
**Douceur des bords** : passage progressif autour de la personne (cheveux). **Retirer le reflet** : enlève la teinte
verte que le fond renvoie sur les bords et la peau.

**Masque** (**Rectangle** ou **Ellipse**) : ne garde que l'intérieur de la forme, le reste devient transparent.
**Centre** et **Taille** en % de l'image, **Bord doux**, **Inverser** pour garder l'extérieur. Exemples : cacher un
élément, faire un rond autour d'un visage, montrer deux fois la même personne (deux clips filmés au même endroit,
l'un masqué à moitié sur la piste du dessus). Avec des images clés, le masque peut suivre un mouvement.

## Égaliseur, compresseur et plugins d'une piste

Clic droit sur une piste audio > **Égaliseur, compresseur et plugins de la piste A…**. Les réglages s'appliquent à tous les
clips de la piste et s'entendent tout de suite pendant la lecture.

- **Égaliseur** : cinq curseurs de −12 à +12 dB : **Graves** (80 Hz), **Bas-médiums** (250 Hz), **Médiums** (1 kHz),
  **Présence** (4 kHz), **Aigus** (12 kHz). Un clic sur le nom d'un curseur le remet à 0 dB.
- **Réglage tout fait** : Voix plus claire, Voix plus chaude, Moins de grondement (vent, pas, ronflement), Plus de
  graves, Musique plus brillante, Moins de sifflements, Radio / téléphone.
- **Compresseur** (Léger, Moyen, Fort) : rapproche les passages forts et faibles ; une voix s'entend mieux et plus
  régulièrement.

Un limiteur évite la saturation quand le son est monté. **Annuler** remet les réglages d'avant ; **Tout remettre à
plat** remet l'égaliseur et le compresseur à zéro. Le menu indique « (réglés) » quand une piste a un égaliseur, un
compresseur ou des plugins.

### Plugins audio (VST3, CLAP)

Des effets de son d'autres éditeurs (réverbération, débruiteur, de-esser, limiteur, effets de voix…) au format
**VST3** ou **CLAP** se posent sur une piste, après l'égaliseur et le compresseur.

- **Ajouter…** : la première fois, Pixane Video cherche les plugins installés dans les dossiers VST3 et CLAP de
  Windows (`C:\Program Files\Common Files\VST3`, `…\CLAP`, et les mêmes dans `%LOCALAPPDATA%\Programs\Common`)
  et dans le dossier **Plugins audio** des Préférences (onglet Dossiers). **Chercher à nouveau les plugins installés**
  après en avoir installé d'autres. Seuls les effets sont proposés (pas les instruments).
- **Régler…** (ou double-clic) ouvre la fenêtre du plugin ; un plugin sans fenêtre à lui reçoit des curseurs. Les
  changements s'entendent pendant la lecture et sont gardés dans le projet.
- Le son passe par les plugins **de haut en bas** (**Monter** / **Descendre**) ; la **case** coupe un plugin sans le
  retirer. Les plugins servent aussi à l'exportation.
- Un plugin introuvable (projet ouvert sur un autre ordinateur) est signalé et passé : le son continue sans lui.
- La recherche et les fenêtres de réglage tournent à part : un plugin qui plante à ce moment-là ne ferme pas Pixane
  Video. Pendant la lecture, il tourne dans Pixane Video : **enregistrez votre projet** avant d'essayer un nouveau
  plugin. Les plugins ne sont pas livrés : chacun garde la licence de son éditeur.

## Capturer l'écran ou la webcam

**Montage > Capturer l'écran ou la webcam…** : pour un tutoriel, une partie de jeu, une présentation.

- **Écran** : l'écran à filmer (ou Aucun), **Fluidité** 30 ou 60 images par seconde, **Montrer la souris**.
- **Zoom qui suit la souris à chaque clic (tutoriels)** : la souris est notée pendant l'enregistrement ; une fois la
  capture posée, l'image s'agrandit en douceur un peu avant chaque clic, suit la souris, puis revient à l'écran entier
  (les clics proches ne font qu'un seul zoom). Ce sont des **images clés** de zoom et de position du clip : changez-les
  dans **PROPRIÉTÉS**, ou décochez **Zoom qui suit la souris à chaque clic** dans le clic droit du clip pour les
  retirer (et cochez-le pour les remettre). Pour montrer un endroit précis, voyez aussi les modèles **Repères** (flèche,
  cercle, encadré, clic) dans **Montage > Modèles de titres…**.
- **Webcam** : la caméra à filmer en même temps (ou Aucune).
- **Micro** : la voix, enregistrée avec l'écran (ou avec la webcam s'il n'y a pas d'écran).

**● Enregistrer** : après un décompte de 3 secondes, Pixane Video se réduit et une petite barre rouge reste en haut de
l'écran, avec le temps écoulé et **■ Arrêter** ; elle n'apparaît pas dans la vidéo. À l'arrêt, les fichiers (MKV,
image en H.264 par la carte graphique) sont rangés dans Documents\Pixane Video\Captures, ajoutés aux MÉDIAS et posés
à la tête de lecture : l'écran sur une piste vidéo libre, la webcam en petit dans le coin en bas à droite, sur la
piste du dessus (zoom et position à changer dans PROPRIÉTÉS).

Si le micro ou la webcam ne s'ouvre pas, vérifiez dans Windows : Paramètres > Confidentialité et sécurité >
Microphone ou Caméra.

## Voix off et bruit de fond

**Montage > Enregistrer une voix off…** : choisissez le **micro** (la barre **Niveau** montre s'il entend ; parlez
normalement, elle doit monter aux deux tiers), puis **● Enregistrer**. Par défaut : un **décompte** de 3 secondes, le
montage **défile** pendant que vous parlez et son **son est coupé** (pour que le micro ne l'enregistre pas ; avec un
casque, vous pouvez le laisser). **■ Arrêter** : la voix (fichier WAV dans Documents\Pixane Video\Voix off) est posée
à l'endroit où la tête de lecture était au départ, sur une piste de son libre (créée au besoin), et ajoutée aux MÉDIAS.

Si le micro ne s'ouvre pas, vérifiez dans Windows : Paramètres > Confidentialité et sécurité > Microphone.

**Réduire le bruit de fond** (PROPRIÉTÉS d'un clip de son, sous le volume) : **Un peu**, **Moyennement** ou
**Beaucoup**. Enlève le souffle, le ronflement et les bruits constants (ventilateur, frigo, vent léger) d'une voix ;
« Beaucoup » peut rendre la voix un peu métallique. Le bruit est appris en écoutant : il est retiré après une ou deux
secondes de lecture.

## Étalonnage des couleurs

Dans **PROPRIÉTÉS** d'un clip vidéo ou d'une photo :

- **Teinte** (dans EFFETS) : vers le vert (−) ou le magenta (+), en plus de la **Température**.
- **Balance des blancs automatique** : regarde l'image sous la tête de lecture et règle la température et la teinte
  pour que les gris redeviennent gris (photos trop jaunes, trop bleues, trop vertes).
- **ÉTALONNAGE**, trois **roues** : **Ombres**, **Tons moyens**, **Lumières**. Tirez le point vers une couleur pour
  teinter cette partie de l'image (par exemple des ombres bleutées et des lumières chaudes) ; le curseur sous la
  roue la rend plus sombre ou plus claire ; double clic sur la roue : retour au centre.
- **Courbe** : Luminance, Rouge, Vert ou Bleu. Cliquez pour ajouter un point, tirez-le ; clic droit ou double clic
  l'enlève. Une courbe en « S » donne plus de contraste ; **Remettre droite** annule le canal choisi.
- **LUT (.cube)…** : une table de couleurs toute faite (un « look » de film, ou la conversion d'une vidéo filmée en
  profil plat / log). **Force de la LUT** : de 0 à 100 %. « Rassembler le projet » copie aussi le fichier .cube.
- **Retirer l'étalonnage** remet les roues, les courbes et la LUT à zéro.

**Affichage > Histogramme et vectorscope** ouvre une petite fenêtre qui mesure l'image de l'aperçu :
l'**histogramme** (rouge, vert, bleu et luminance : à gauche les noirs, à droite les blancs) et le
**vectorscope** (plus un point est loin du centre, plus la couleur est vive ; les carrés marquent le rouge, le jaune,
le vert, le cyan, le bleu et le magenta ; le trait en pointillé est la ligne des tons de peau).

## Le menu IA

**L'IA de Pixane Video travaille sur votre ordinateur, pas en ligne dans le cloud.** Un service payant, qui calcule sur de gros serveurs, sera souvent plus rapide : un peu d'attente, c'est le compromis que Pixane vous propose. En échange, c'est gratuit et vos vidéos restent chez vous. Plus votre ordinateur est puissant, surtout la **carte graphique**, moins il faut attendre.

Toutes les fonctions d'intelligence artificielle sont réunies dans le menu **IA** (comme dans Pixane Photo). Elles
agissent sur le **clip choisi** de la ligne de temps (ou sur son clip lié : l'image pour enlever un texte, le son pour
la voix et la musique) ; les lignes sont grisées si le clip choisi ne convient pas.
- **Sous-titres automatiques…**, **Traduire les sous-titres…**, **Rechercher dans ce qui est dit…**
- **Enlever un texte (IA)…**, **Enlever un élément (IA)…**, **Remettre l'image d'origine**
- **Détourer la personne (IA)** (case à cocher), **Format du montage et recadrage automatique…**
- **Agrandir ou ralentir (IA)** : **Agrandir ×2 / ×4**, **Ralenti fluide ×2 / ×4 / ×8** (voir plus bas)
- **Enlever la voix (garder la musique)**, **Garder seulement la voix**, **Son d'origine**
- **Réglages de l'IA…** : ouvre les Préférences sur l'onglet Intelligence artificielle (carte graphique, langue).

Ces fonctions restent aussi dans le clic droit d'un clip et dans PROPRIÉTÉS.

**Pendant un calcul** qui affiche une fenêtre d'attente, le montage reste consultable : roulette pour zoomer dans l'aperçu,
glisser pour déplacer l'image agrandie, défiler et zoomer dans la ligne de temps (roulette, Ctrl++ / Ctrl+-). Ce qui
modifie le montage attend la fin. Les fenêtres de travail ont des boutons réduire / agrandir / fermer ; réduire l'une
d'elles réduit tout Pixane Video.

## Détourer une personne (IA)

Dans **PROPRIÉTÉS > EFFETS** d'un clip vidéo ou d'une photo, cochez **Détourer la personne (IA)** : la ou les
personnes sont gardées, le reste devient transparent. Posez le clip sur une piste **au-dessus** d'un autre clip (un
décor, une couleur, une autre vidéo) : on voit ce décor autour des personnes. Sans rien en dessous, le fond est noir.

- Le calcul se fait **en arrière-plan** (avancement « Détourage » en bas de la fenêtre), par la carte graphique
  (DirectML : NVIDIA, AMD ou Intel) ou, à défaut, par le processeur. Ordre d'idée : 15 images par seconde avec une
  carte récente. Le montage reste utilisable pendant ce temps ; la découpe apparaît quand le calcul est fini.
- Un fichier n'est calculé qu'une fois (rangé dans le dossier de travail), même s'il sert dans plusieurs clips. Les
  autres réglages (ralenti, marche arrière, recadrage, zoom…) gardent la découpe.
- La première fois, le modèle **MODNet** (licence Apache 2.0, 25 Mo) est téléchargé depuis Hugging Face (question
  posée, ou bouton des Préférences, ou case de l'installateur).
- Fait pour les personnes (portraits, danseurs, présentateurs). Les objets et les animaux ne sont pas détourés.

## Agrandir ou ralentir une vidéo (IA)

**IA > Agrandir ou ralentir (IA)**, sur le clip vidéo choisi :
- **Agrandir ×2** ou **×4** : l'image devient 2 ou 4 fois plus grande, et l'IA (Real-ESRGAN) redessine les détails au
  lieu de simplement grossir les pixels. Pour une vieille vidéo, une vidéo de téléphone en petite taille, ou une
  vidéo 720p dans un montage 4K. Le son est gardé. Jusqu'à 8K au plus.
- **Ralenti fluide ×2**, **×4** ou **×8** : la vidéo devient 2, 4 ou 8 fois plus lente, et l'IA (RIFE) invente les
  images qui manquent entre les vraies : le mouvement reste fluide, sans saccade (le ralenti ordinaire répète les
  images). Sans son (un son ralenti n'aurait pas de sens).

Seule la **partie utilisée** du clip est calculée. Le résultat est un nouveau fichier (dossier **IA** à côté des projets,
en H.265 de très bonne qualité), ajouté à **MÉDIAS** et posé **au même endroit sur la piste du dessus** ; l'original
est **désactivé** en dessous (clic droit > **Activer le clip** pour le retrouver, ou **Annuler**). Les couleurs, le
recadrage et le cadre du clip sont repris. Une fenêtre montre l'avancement et le temps restant ; **Arrêter** à tout
moment. Le calcul se fait sur cet ordinateur, par la carte graphique (sinon par le processeur, beaucoup plus lent) ;
compter de quelques secondes à quelques minutes par seconde de vidéo selon la taille. Les modèles (Real-ESRGAN 5 Mo,
BSD-3 ; RIFE 4.25 22 Mo, MIT) sont téléchargés une seule fois, à la première utilisation (aussi dans **Réglages de
l'IA…**). Le clip doit être à sa vitesse normale (100 %).

## Enlever un texte ou un élément (IA)

Pour enlever d'une vidéo un titre, un nom d'artiste ou un logo incrusté : clic droit sur le clip > **Enlever un texte
(IA)…**. Une fenêtre montre une image du clip, avec les textes trouvés **encadrés** :

- gardez les cadres des textes à enlever ; **clic droit** (ou Suppr) sur un cadre pour le retirer (par exemple une
  enseigne qui fait partie du décor) ;
- tracez vos propres rectangles avec la souris si un texte n'est pas trouvé ;
- ou choisissez l'outil **Pinceau** et peignez sur le texte (forme libre : logo arrondi, texte en biais) ; la
  **Gomme** efface une partie de la peinture ; la **taille** se règle avec la glissière ou **Ctrl + molette**.
  Avec **tout le rectangle**, exactement ce qui est peint est enlevé ; avec **les lettres seulement**, l'IA cherche les
  lettres dans la peinture ; avec **tout le bloc**, chaque tache peinte où il y a du texte est enlevée en entier ;
- **zoom** : la **molette** agrandit l'image sous la souris (ou **−**, **+**, **100 %**, **Toute l'image**) ; bouton du
  milieu, ou **Espace** + glisser, pour se déplacer dans l'image ;
- un cadre se **déplace** en le glissant et s'**agrandit** par ses coins ;
- **début et fin** : amenez la glissière sur la première image du texte, **Début ici**, puis sur la dernière, **Fin
  ici** (flèches ◀ ▶ : image par image), ou tirez les bouts de la bande **Partie**. Seule cette partie est refaite :
  utile quand plusieurs textes se suivent. **Tout le clip** revient à tout. Le texte qui apparaît en fondu : prenez le
  fondu entier ;
- **Enlever et passer à la partie suivante** : la fenêtre revient à l'image qui suit, avec les mêmes cadres, pour le
  texte d'après ;
- si le texte n'est pas encore là sur l'image montrée, choisissez une autre image avec la glissière, puis **Chercher
  les textes sur cette image** ;
- **À enlever** : **les lettres seulement** (titres, noms), **tout le bloc** autour du texte (logo avec un dessin) ou
  **tout le rectangle**, même sans texte (logo d'une chaîne). Pour un logo (dessin, cadre, carré blanc…), choisissez
  **tout le rectangle** : c'est le plus sûr.

Avec **les lettres seulement**, un titre qui ne bouge pas est enlevé **lettre par lettre**, ombre comprise : le décor
visible entre les lettres n'est pas touché. Pixane Video mesure aussi quand le titre apparaît et disparaît : pendant un
fondu il est enlevé jusqu'au bout, et une image où il n'est pas là reste intacte, même après un changement de plan.
La finition par l'IA vidéo n'est alors pas utilisée pour ces images : elles sont déjà nettes, et le calcul est bien plus
court. Un titre qui bouge ou grandit est refait en rectangle, comme avant.
Un titre d'une **couleur franche** (rose, blanc…) est reconnu à sa couleur : les visages et les objets derrière lui ne
sont pas refaits. Sur un **fond uni ou flou**, le dégradé et le grain de l'image sont prolongés sous les lettres.

**Petit à petit** : après un premier texte, clic droit > **Enlever un autre texte (IA)…** pour en ajouter un autre
(une ligne, puis une autre…). Les textes déjà enlevés **restent enlevés** : ils sont montrés en gris dans la fenêtre,
et le nouveau texte est calculé sur l'image déjà nettoyée. **Remettre le dernier texte enlevé** retire seulement le
dernier ; **Remettre l'image d'origine** les retire tous.

**Enlever un élément** (objet, tache, logo, passant…) : clic droit sur le clip > **Enlever un élément (IA)…**. C'est la
même fenêtre, sans recherche de texte : peignez l'élément (ombre et reflet compris) ou tracez un rectangle autour, puis
choisissez le **début** et la **fin**.

- L'élément **ne bouge pas** dans l'image : une seule partie, tout le temps où il est là.
- L'élément **bouge** : cochez **Suivre l'élément qui bouge (IA)**. Choisissez une image où il se voit bien et montrez-le
  **sur cette seule image** : un cadre par élément (un autour de la personne, **un autre autour de son ombre** : elle
  n'est pas comprise d'office), ou un peu de peinture dessus. **Voir le suivi** calcule et montre en rouge ce qui sera
  enlevé ; déplacez la glissière pour vérifier. S'il en manque, ajoutez un cadre sur la même image. Puis **Enlever
  l'élément**. Les bords très flous ou une ombre très fine peuvent laisser un petit reste.
- **Cordes, fils, antennes** : trop fins pour être suivis. Cochez **Inclure les parties fines (cordes, fils, antennes)** :
  tout l'intérieur de la silhouette tendue autour de l'élément (comme un élastique) est enlevé. Pour un bateau, une grue,
  un vélo… ; laissez la case décochée pour une personne.
- **Sans le suivi**, ou s'il n'y arrive pas (élément très flou, très petit) : travaillez par **petites parties** (une demi-seconde à deux secondes). Peignez tout l'endroit où
  il passe pendant cette partie, **Fin ici**, puis **Enlever et passer à la partie suivante** : déplacez le cadre (ou
  repeignez), choisissez la fin, et ainsi de suite. Plus la partie est courte, plus la zone est petite et meilleur est
  le résultat. Les parties d'une série se connaissent : aucune ne reprend l'élément comme décor, et **Remettre le
  dernier** les retire ensemble.
- Avant le début et après la fin, l'endroit doit être **libre** : Pixane Video y prend le vrai décor.
- Avec le suivi, chaque endroit caché est suivi d'image en image jusqu'au moment où il est vraiment visible ; ce qui ne
  l'est jamais est inventé **une seule fois** puis suit le mouvement de la caméra : le décor refait ne fourmille pas,
  même quand la caméra accompagne la personne pendant tout le plan.
- Avec le **moteur IA de la Suite Pixane** (ComfyUI avec Flux Fill), ce décor inventé est **redessiné en haute
  définition** par Flux Fill : arbres, pavés, herbe nets au lieu d'un flou « aquarelle ». Le moteur est démarré tout
  seul, caché, s'il n'est pas déjà ouvert (un peu de patience la première fois), et compte environ une minute de plus
  par partie inventée. Réglage : **Préférences > Intelligence artificielle > Enlever un élément qui bouge**.
- Le moteur IA est **le même pour toute la Suite** : **IA > Installer le moteur IA…** (ou le bouton du même nom dans les
  Préférences, ou la case de l'installateur) l'installe s'il n'est pas sur l'ordinateur (environ 30 Go avec l'IA vidéo, depuis GitHub et
  Hugging Face, carte NVIDIA demandée ; licence FLUX.1 [dev] non commerciale à accepter). S'il est déjà là (installé par
  Pixane Photo ou ComfyUI), Pixane Video n'y ajoute que ce qui lui manque. On peut arrêter : l'installation reprend plus
  tard où elle s'est arrêtée. Sans ce moteur, LaMa travaille seul.
- **Pixane Photo et Pixane Video ouverts en même temps** : le moteur étant commun, Pixane Video attend que le moteur
  ait fini un calcul de Pixane Photo avant de lancer le sien. Il vérifie aussi qu'il reste assez de mémoire libre ; sinon,
  il vide d'abord le moteur et fait une courte pause. Les gros modèles des deux logiciels ne sont jamais chargés
  ensemble et l'ordinateur ne se retrouve pas à court de mémoire.
- **Finition par l'IA vidéo** (texte ou élément) : avec les modèles vidéo du moteur IA (Wan 2.1 VACE, environ 11 Go,
  case cochée d'origine dans **Installer le moteur IA…**), la zone effacée est ensuite **refaite sur toute une suite
  d'images d'un coup** : plus de rectangle plus flou, de tache ni de décor qui saute d'une image à l'autre. Le **grain**
  d'origine (neige d'une télé, pellicule, bruit vidéo) est repris autour de la zone et reposé dedans. Compter environ
  2 minutes de plus par tranche de 2 secondes. Réglage : **Préférences > Intelligence artificielle > Enlever un texte ou
  un élément** ; le **mode rapide** (environ 4 fois plus vite) invente parfois des objets (lettres, taches) : Pixane
  Video refait alors le morceau en mode normal quand il le voit, mais pas toujours. Dans les deux modes, chaque morceau
  refait est **comparé au premier effacement** : si l'IA vidéo y a dessiné autre chose que le décor (un objet, un
  visage…), ce morceau est refusé et le premier effacement est gardé.
- En bas à gauche, la pastille **Moteur IA** prend la couleur de son état : prêt (verte), en veille (grise : installé,
  il démarre tout seul quand il faut), démarrage (orange qui clignote), pas installé ou sans Flux Fill (rouge : un clic
  ouvre l'installation).
- Un élément très grand, ou devant un décor qui bouge (foule, eau), se voit davantage après le calcul.

Seul ce qui est dans les cadres est enlevé, pendant la partie choisie. Pour chaque endroit caché par le texte, Pixane Video
va chercher le **vrai décor** dans les autres images de la vidéo (avant ou après, quand la caméra a bougé ou quand le
texte n'est pas là), en pleine définition ; ce qui n'est visible dans aucune image est **inventé par l'IA** d'après ce
qui l'entoure, petit morceau par petit morceau pour rester net.

- Le calcul se fait **en arrière-plan** (avancement « Texte à enlever » ou « Objet à enlever » en bas de la fenêtre) ; le clip garde son
  texte en attendant. Ordre d'idée : une minute par seconde de texte en 4K, beaucoup moins en HD.
- **Arrêter** (lien à côté de l'avancement) met fin au calcul ; le clip garde son texte. Si la partie à traiter dure plus
  de 10 secondes, Pixane Video prévient avant de lancer : pour une seule image, réglez **Début ici** et **Fin ici**.
- **Votre fichier n'est pas modifié** : clic droit > **Remettre l'image d'origine** pour revenir en arrière (ou
  Annuler). Le résultat est rangé dans le dossier de travail.
- Meilleur résultat quand la caméra bouge ou quand le texte apparaît et disparaît : le vrai décor est alors visible
  ailleurs. Sur un plan fixe avec un texte qui ne part jamais, le décor est entièrement inventé.
- La première fois, deux modèles (licence Apache 2.0, 213 Mo en tout) sont téléchargés : **PP-OCRv4** pour trouver le
  texte et **LaMa** pour refaire ce qui est caché (question posée, ou boutons des Préférences). Pour suivre un élément,
  le modèle **SAM 2.1** (Meta, licence Apache 2.0, 165 Mo) est téléchargé en plus, de la même façon.
- **Ombre portée et vrai décor** : l'ombre douce d'un titre (gris posé sur un mur clair) est enlevée avec lui. Quand
  le décor caché est visible plus tard dans le plan (le titre disparaît, la caméra glisse lentement), Pixane Video va
  le chercher jusqu'à quelques secondes plus loin, le recale exactement et le reprend au lieu de l'inventer.
- **Grain vivant** : quand la zone refaite reste figée alors que le décor scintille (grain de la vidéo, poussière et
  rayures de pellicule, neige d'une télé), Pixane Video y repose le grain de la même image, pris juste à côté : la
  zone ne se voit plus comme une fenêtre immobile. Là où le décor refait bouge déjà comme autour, rien ne change.
- **Contrôle automatique** : à la fin du calcul, Pixane Video regarde **chaque image** refaite, et celles juste avant
  et juste après la partie. Il mesure quelle part du texte d'origine se voit encore, en comparant l'endroit du texte au
  décor voisin. S'il trouve quelque chose, une fenêtre le dit, avec les temps, et **Voir l'endroit** y amène la lecture :
  - **le texte est encore visible juste à côté de la partie** : c'est souvent la fin d'un fondu ; allongez le début ou
    la fin de la partie et relancez ;
  - **une trace du texte reste visible** de tel temps à tel temps (environ x %) ;
  - **le contour des lettres reste visible, immobile**, pendant toute la partie (alors que le décor bouge).
  Sans fenêtre, rien n'a été trouvé : c'est bon signe, mais regardez quand même le résultat.
- Enlevez seulement des textes sur des vidéos que vous avez le droit de modifier.

## Enlever ou garder la voix (IA)

Pour une chanson : enlever la voix (garder la musique, pour un karaoké ou un fond musical) ou garder seulement la
voix.

- Clic droit sur un clip de son, ou sur une vidéo avec son lié > **Voix et musique (IA)** :
  - **Enlever la voix (garder la musique)** ;
  - **Garder seulement la voix** ;
  - **Son d'origine** (pour revenir en arrière ; **Annuler** marche aussi).
- Pixane Video sépare la voix et la musique **une fois par fichier**, en arrière-plan (environ une minute et demie
  pour une chanson de 3 min 30). L'avancement s'affiche en bas de la fenêtre ; en attendant, le son d'origine est
  joué. Le résultat est gardé dans le dossier de travail (sous-dossier « voix ») : les autres clips du même fichier
  sont ensuite immédiats.
- Le choix vaut pour ce clip : on peut, par exemple, garder la voix au début et l'enlever au refrain en coupant le
  clip en deux. La forme d'onde montre le son vraiment joué, et l'exportation utilise le son séparé.
- La séparation est très bonne mais pas parfaite : il peut rester un léger écho de la voix ou des instruments.
- La première fois, le modèle **HT-Demucs** (Meta, licence MIT, 166 Mo) est téléchargé depuis Hugging Face
  (question au premier usage, ou **Édition > Préférences > Intelligence artificielle**, ou case de l'installateur).
  Ensuite, **tout se fait sur l'ordinateur**, par le processeur (ce modèle demande plus de mémoire que n'en ont les
  cartes graphiques courantes).

## Piloter Pixane Video par un assistant IA

Un assistant IA (Claude Code, Claude Desktop ou un autre logiciel compatible **MCP**) peut faire le montage à votre
place : « coupe la vidéo à 12 secondes, mets un fondu enchaîné, ajoute le titre Vacances 2026 en jaune pendant
3 secondes, puis exporte pour YouTube ».

**Quels assistants ?** Pas seulement Claude : Pixane Video utilise **MCP**, un protocole ouvert.

| Assistant | Branchement à Pixane Video |
|---|---|
| **Claude Code**, **Claude Desktop** (Anthropic) | en un clic |
| **Codex** (OpenAI), **Gemini CLI** (Google), **LM Studio** (IA sur votre PC) | en un clic aussi ; réglages faits d'après leur documentation, pas encore essayés en situation réelle |
| **Cursor**, **VS Code** avec GitHub Copilot | à la main, avec **Copier le texte d'installation** ; compatibles d'après leur documentation, pas encore essayés avec Pixane Video |
| Autre logiciel qui accepte un serveur MCP local (« stdio ») | à la main, de la même façon |

Un assistant utilisé seulement dans le navigateur (le site de ChatGPT, par exemple) ne peut pas se brancher directement :
Pixane Video n'est accessible que depuis votre ordinateur.

Pour **Codex**, **Gemini CLI** et **LM Studio** : boutons **Brancher à…** dans les Préférences, puis relancez l'assistant. Le
reste de sa configuration est gardé, avec une copie terminée par `.avant-pixane`. Dans LM Studio, activez ensuite
`pixane-video` dans les outils de la conversation, avec un modèle qui sait utiliser des outils.

- **Préférences > IA** : cliquez **Brancher à Claude Code** ou **Brancher à Claude Desktop**. Pixane Video s'inscrit
  lui-même dans l'assistant (pour tous les dossiers dans Claude Code ; le reste de la configuration de Claude Desktop
  est gardé, avec une copie terminée par `.avant-pixane`) et coche **Laisser un assistant IA piloter Pixane Video**
  (décoché au départ) : cliquez **OK**, puis redémarrez l'assistant (Claude Desktop : quittez-le aussi dans la zone de
  notification). C'est à faire une seule fois.
- Autre assistant compatible MCP, ou pour le faire vous-même : **Copier le texte d'installation** et suivez-le.
- Encore plus simple : **IA > Ouvrir Claude Code (piloter Pixane Video)** ouvre Claude Code dans un terminal, déjà
  branché (rien à inscrire ni à redémarrer) ; la case de l'assistant se coche. Claude Code doit être installé (compte
  Claude nécessaire) : sinon, Pixane Video propose sa page d'installation.
- À l'installation de Pixane Video, la case **Brancher Pixane Video aux assistants IA installés sur ce PC** fait le
  branchement avec ceux qui sont déjà là (Claude, Codex, Gemini CLI, LM Studio) (sinon, rien ne se passe).
- En bas de la fenêtre, la pastille **Assistant IA** prend la couleur de son état : grise (non connecté), orange qui
  clignote (Claude Code démarre et se branche), verte (**connecté : Claude Code** ; heures de connexion et de dernière
  action dans la bulle d'aide), rouge (problème : pas de port libre, clé refusée). Quand on ferme l'assistant, elle
  redevient grise ; un assistant resté ouvert pendant que Pixane Video redémarre se rebranche à sa prochaine demande.
- Pixane Video doit être ouvert. Le branchement ne marche que **sur cet ordinateur** et il est protégé par une clé
  tirée au hasard. Pixane Video n'envoie rien sur Internet ; ce que vous dites à l'assistant suit les règles de
  l'assistant que vous avez choisi.
- L'assistant peut : lire le montage, importer et poser des médias, couper, rogner, déplacer, supprimer, ajouter
  des pistes, des titres, des transitions, des fondus, des marqueurs, régler le volume, la vitesse et les couleurs,
  regarder une image du montage, annuler, et mettre une exportation dans la file. Il sait aussi recadrer, faire un
  Ken Burns, un fond vert, un masque, poser une LUT, **détourer la personne**, changer le mode de fusion et le cadrage,
  masquer ou couper une piste, supprimer une piste, désactiver un clip, changer le format du montage (vertical…),
  **enregistrer le projet**, garder seulement **la voix ou la musique** (IA), **agrandir** ou **ralentir** un clip
  (IA). Il sait aussi **enlever un texte ou un élément** d'un clip avec le moteur de Pixane Video : il donne la zone
  (ou laisse trouver le texte), le début et la fin, suit l'élément qui bouge, regarde l'avancement du calcul puis
  vérifie le résultat image par image. Pour les sous-titres automatiques, **Égaliser le volume**, la musique sous la
  voix, le format avec recadrage automatique, le multicaméra, le rythme, le visualiseur, la voix off et la capture, il
  ouvre la fenêtre : c'est vous qui lancez le calcul.
- **Sa façon de travailler** : il utilise **d'abord les outils de Pixane Video** et regarde le résultat. Si ce n'est
  toujours pas assez propre, il peut faire mieux par ses propres moyens sur votre PC (Claude Code, par exemple, avec
  ffmpeg ou un petit programme), puis il remet le résultat dans le montage comme **un nouveau fichier vidéo** : il
  reste annulable et il vous dit ce qu'il a fait. Il ne touche jamais à vos fichiers d'origine.
- **Tout reste sous votre contrôle** : chaque changement va dans l'historique (Ctrl+Z) et dans le panneau
  **Changements de l'assistant**. **Garder** les accepte tous ; **Tout refuser** remet le montage comme il était
  avant le premier changement (Ctrl+Z les retrouve si vous changez d'avis).

## Titres

- **Montage > Ajouter un titre** et choisir un modèle, ou **Ctrl+T** (titre centré), ou le bouton **Ajouter un titre**.
  Le titre se pose à la tête de lecture, sur la **piste choisie** (dernière piste cliquée ; **V2** si aucune). Si
  cette piste est déjà occupée à cet endroit, il va sur la première piste libre au-dessus, ou sur une nouvelle piste
  en haut : un titre ne coupe jamais un clip déjà posé.
- Huit modèles : **titre centré**, **titre et sous-titre**, **bandeau** (nom et lieu, en bas à gauche), **bandeau
  artiste et titre** (avec logo, voir plus bas), **texte
  encadré**, **générique qui défile** (de bas en haut, pour la fin du film), **machine à écrire** (les lettres
  apparaissent une à une) et **texte défilant** (une ligne qui traverse l'image de droite à gauche, comme une info en
  continu ; plusieurs lignes du texte sont mises bout à bout).
- **Ajouter une police** : **Fichier > Ajouter une police…**, ou le bouton **+** à côté de la liste **Police**. Choisissez un ou
  plusieurs fichiers .ttf, .otf ou .ttc, ou directement le **.zip** téléchargé. La police est installée pour votre compte Windows :
  elle sert aussi dans les autres logiciels, et se retire dans **Paramètres de Windows > Personnalisation > Polices**.
- **Montage > Modèles de titres…** : des titres animés prêts à remplir. Choisissez un modèle à gauche, mettez votre
  **logo**, vos **couleurs**, vos **textes**, la police, la taille et la position : l'animation se voit tout de suite, puis
  **Ajouter**. Le logo, les couleurs et la police sont gardés pour la fois suivante ; tout se change ensuite dans
  **PROPRIÉTÉS**. Sans logo, le texte prend sa place.
  À gauche, les catégories s'ouvrent et se ferment d'un clic : modèles, familles de bandeaux, puis arrivées et effets
  du texte et du logo ; un clic sur un effet l'essaie dans le grand aperçu, au-dessus des réglages.
  **Repères (tutoriels)** : **Flèche** (avec un texte, « Cliquez ici »), **Cercle d'attention** qui se trace, **Encadré**
  et **Clic** (un point et deux ondes) ; placez-les sur l'endroit à montrer à la souris dans l'aperçu (ou avec la position
  de **PROPRIÉTÉS**), tournez la flèche avec la rotation ; le texte peut rester vide.
- Pour un titre déjà posé, **PROPRIÉTÉS > Voir les arrivées et les effets…** ouvre la même fenêtre avec seulement ses
  arrivées et ses effets : essayez-les dans l'aperçu, puis **Appliquer** (la fenêtre se ferme, le titre change).
  - **Bandeau artiste et titre** (voir plus bas) ; **Nom et fonction** (interview, présentation) : le logo arrive en
    pirouette, une barre monte et les plaques du nom et de la fonction se déroulent. **Lieu et date** (voyage, reportage) :
    une barre monte, la plaque se déroule, le lieu arrive par le bas et la date glisse. **Temps qui défile**, au choix :
    aucun, **code temporel du montage** (heures:minutes:secondes:images, celui de la ligne de temps à l'endroit où le titre
    est posé ; il suit si vous déplacez le titre), **chronomètre** (depuis le début du titre, au dixième de seconde) ou
    **heure qui avance** à partir du champ « Heure » (par exemple 14:30 ou 14h30). Les chiffres changent sans faire bouger
    le reste du titre. **Réseaux sociaux** : votre logo tombe et rebondit dans une plaque arrondie avec une phrase
    (« Suivez-nous ») et votre nom ou @pseudo ; un bouton (« S'abonner ») apparaît, se fait cliquer et devient « Abonné ✓ »
    (textes et couleurs à vous). **Logo seul en 3D** : le logo s'assemble au centre de l'image, avec un texte et une petite
    ligne centrés dessous (facultatifs).
  - **36 bandeaux** (titre et sous-titre, avec un effet derrière le texte), rangés par **famille** (liste en haut de la
    fenêtre) : *plaques* (simple, deux plaques décalées, biseautée, arrondie, coin coupé, ombre de couleur), *lignes*
    (ligne qui se trace, double ligne, crochets, cadre qui se dessine, trait vertical, soulignement épais), *formes*
    (bandes obliques, triangles, cercles, hexagones, vague, coup de pinceau), *dégradés et lumière* (dégradé, cadre néon,
    reflet, halo, duo de couleurs, lumière qui balaie), *styles* (journal télévisé avec étiquette « En direct », info
    urgente, mariage, enfants, jeux vidéo, cinéma, rétro années 80, papier déchiré, ruban, bulle de discussion, étiquette,
    écran techno). Toutes les couleurs se changent ; les arrivées et effets du texte s'y appliquent aussi.
  - **Arrivée du logo** : celle du modèle, posé à plat en relief, pirouette, suspendu qui se balance, qui tombe et rebondit,
    qui arrive en roulant, assemblé en morceaux, contour dessiné. **Effet du logo** : particules, ondes, étincelles,
    confettis, rayons de lumière, nuage de poussière, reflet qui traverse le logo, ou aucun. Les effets prennent vos
    couleurs. La sortie est l'arrivée jouée à l'envers. Le **contour du logo** peut être transparent (« Canal alpha » dans
    la fenêtre de couleur : 0 = invisible, 255 = plein).
  - **Arrivée du texte** : celle du modèle, ou lettre par lettre (liste ci-dessous). **Effet du texte** : sur le texte en
    place, avec sa **couleur d'effet**. Dans les modèles, l'effet va au texte principal.
  - **Enregistrer comme mon modèle…** garde tous ces réglages sous un nom, dans la liste (par exemple un par client ou
    par chaîne). **Enlever** le retire ; les titres déjà posés ne changent pas.
- Générique et texte défilant : la **vitesse** se règle en pixels par seconde ; en changeant de modèle, la durée du
  titre est calculée pour que tout le texte défile.
  Quand le texte est rallongé ou raccourci, la durée le suit (tant qu'elle n'a pas été changée à la main, et sans passer
  sur le clip suivant). Coupé en deux, le défilement continue dans le second morceau.
- **Bandeau artiste et titre** (clips musicaux) : au moment de l'ajout, une fenêtre demande l'**artiste**, le **titre** et
  l'**année** (facultative), avec un aperçu. Si la vidéo sous la tête de lecture s'appelle « Artiste - Titre (2015) », les
  champs sont déjà remplis. Dans les **options**, gardées pour la prochaine fois : le **logo** (PNG, SVG, JPEG, WebP, AI
  ou PDF ; un logo trop grand est ramené dans sa zone, sans être déformé), les **couleurs** (première et deuxième
  couleurs, titre, artiste) et la **police**. L'animation se fait toute seule, avec n'importe quel logo, et tout repart avant la
  fin du clip (7 secondes au départ ; rallongez-le, l'animation s'adapte). Le logo est gardé dans
  le projet. Prenez un logo à **fond transparent** : avec un fond plein (JPEG), c'est une plaque qui se voit. Tout se change ensuite dans **PROPRIÉTÉS**.
  Trois **styles** au choix, dans la fenêtre d'ajout (aperçu animé : cliquez dessus pour le revoir) puis dans PROPRIÉTÉS :
  **Pixels** (des pixels colorés s'assemblent pour former le bandeau, puis il repart en pixels), **Vinyle** (la pochette se
  pose, un disque en sort et tourne, l'année est écrite dessus ; sans logo, une note de musique) et **Onde sonore** (un point de
  lumière trace une onde et découvre les textes ; l'onde bouge d'elle-même, elle ne suit pas la musique). Un logo foncé est posé sur un
  fond clair. « Vinyle » reste ouvert 3 secondes de plus. **Taille** : le titre (avec l'année) et l'artiste se règlent chacun à part, de 50 à
  200 %, dans les trois styles ; le reste du bandeau s'adapte. Les autres modèles de titres ont le même réglage : **Taille du texte
  principal** et **Taille du second texte**.
- **Logo d'exemple** : les modèles avec un logo montrent celui de Pixane Photo. **Choisir** met le vôtre, gardé pour la
  prochaine fois ; **Enlever** l'enlève.
- **Polices** : toutes les polices installées sur l'ordinateur sont proposées. Une police installée pendant que Pixane
  Video est ouvert apparaît tout de suite dans les listes, sans redémarrer (un message l'annonce en bas de la fenêtre).
- Le titre choisi se règle dans **PROPRIÉTÉS** : texte (plusieurs lignes), sous-titre, police, taille, gras,
  italique, couleur, contour (avec transparence), ombre, fond (avec transparence), position (grille de 9 places), animation d'**entrée**
  et de **sortie** (aucune, fondu, glissement, zoom, zoom avec rebond, par la gauche, la droite, le haut ou le
  bas, ou **lettre par lettre**), **effet du texte**, vitesse du générique, du texte défilant et de la machine à écrire.
- **Lettre par lettre** : lettres qui montent, qui tombent et rebondissent, qui pivotent en 3D, zoom lettre par lettre,
  vague, machine à écrire (curseur), flou qui devient net, lettres éparpillées, lettres au hasard (décodage), mot par mot,
  contour dessiné puis rempli. La sortie est la même animation jouée à l'envers. Les écritures dont les lettres se lient
  (arabe, hindi…) arrivent par lignes entières.
- **Effet du texte** : reflet (toutes les 5 secondes), lueur (néon) qui palpite, dégradé qui bouge, soulignement, épaisseur
  3D, **néon en tubes** (le contour des lettres devient un tube lumineux qui s'allume lettre par lettre en grésillant ;
  ensuite une lettre clignote de temps en temps), néon en deux couleurs (un mot sur deux prend la couleur du texte), néon
  avec un cadre ; et aussi : glitch (l'image saute par moments), couleurs séparées, chrome, doré (avec un éclat qui
  passe), ombre longue, double contour, lettres coupées en deux puis rejointes, tranches qui glissent, surligneur qui
  passe, craie, pochoir, paillettes, lettres en points (LED), mots qui grossissent à tour de rôle, ondulation, lettres en
  verre, tampon, contour en pointillés qui tourne, feu doux, rétro années 80. La couleur se choisit à côté ; pas d'effet sur le karaoké, le générique et le texte défilant.
- Un titre se déplace, se rogne, se coupe et se supprime comme un clip. Il peut aussi aller sur la piste V1 (fond
  noir) en le glissant.
- Les titres sont dessinés par Pixane Video et gardés dans le dossier de travail
  (`%LOCALAPPDATA%\Pixane\Pixane Video\travail`).

## Particules (à l'essai)

**Montage > Ajouter des particules (essai)** pose un clip de particules sur une nouvelle piste, au-dessus du montage, de
la tête de lecture jusqu'à la fin (au moins 10 s). Dans **PROPRIÉTÉS**, choisissez la **sorte** : neige, pluie,
confettis, étincelles, braises, poussière dans la lumière, bulles, étoiles scintillantes ; puis la **quantité**, la
**taille**, la **vitesse**, le **vent** (vers la gauche ou la droite) et les deux **couleurs** (une nouvelle sorte prend
ses couleurs conseillées). Le fond est transparent : on voit la vidéo dessous. Rallongez, coupez ou déplacez le clip
comme un titre ; on peut en mettre plusieurs (neige légère + grosse neige…). Les particules sont calculées : l'aperçu et
l'exportation sont identiques.

Pour un feu ou une fumée réalistes, mieux vaut une vraie vidéo d'effet filmée sur fond noir, posée au-dessus en mode de
fusion **Écran** (voir Effets).

## Visualiseur audio

Des barres qui bougent avec la musique, par-dessus la vidéo ou une image (pochette animée, clip musical) :

- **Montage > Ajouter un visualiseur audio**, ou clic droit sur un clip de son ou de vidéo > **Ajouter un
  visualiseur audio**. Il est posé sur une **nouvelle piste vidéo, au-dessus des autres** : sur la durée du clip
  choisi (en écoutant sa piste audio), ou sur tout le son du montage.
- Pixane Video écoute d'abord le son une fois (quelques secondes par chanson, en arrière-plan) ; les barres
  apparaissent dans le moniteur quand c'est fait. Le résultat est gardé dans le dossier de travail.
- Réglages dans le panneau **PROPRIÉTÉS** (un petit aperçu bouge avec une musique d'exemple) :
  - **Style** : barres, barres en miroir (de part et d'autre d'une ligne), cercle (barres autour d'un rond),
    onde (courbe remplie) ;
  - **Son écouté** : tout le son du montage, ou une seule piste audio (par exemple la musique, sans la voix) ;
  - **Couleurs** : un dégradé de la couleur de gauche à celle de droite (violet → bleu au départ) ;
  - **Barres** (8 à 160), **Largeur** et **Hauteur** (en % de l'image), **Sensibilité** (les barres montent plus
    ou moins), **Place** dans l'image (grille de 9 cases).
- C'est un clip comme un titre : il se déplace, se rogne, se coupe, et peut avoir un fondu d'ouverture ou de
  fermeture. Il suit toujours le son qui joue au même moment : si la musique est déplacée ou coupée, le
  visualiseur suit.
- **Place à gauche ou à droite** : la largeur passe à 45 % (sinon il n'y aurait pas la place de bouger) et revient au
  milieu ; elle reste réglable. Le cercle garde sa taille.
- Les graves sont à gauche, les aigus à droite (en haut du cercle les graves, en bas les aigus).

## Sous-titres

**Sous-titres automatiques** (menu **Sous-titres > Sous-titres automatiques…**) : Pixane Video écoute la parole du
montage et l'écrit en sous-titres.

- Choisir la **langue parlée** (ou « Détecter automatiquement ») : français, anglais, allemand, espagnol, italien,
  néerlandais… (près de 30 langues dans la liste ; le modèle en connaît 99).
- **Longueur** : deux lignes au plus (conseillé), une ligne courte (pratique pour TikTok, Instagram), ou des phrases
  entières. Un sous-titre s'arrête aussi à chaque **silence**, et les lignes sont équilibrées (pas de mot tout seul).
- **Créer les sous-titres** : le son de toutes les pistes audio **non coupées** est écouté. Pour ne pas écrire la
  musique d'un clip, coupez sa piste (bouton du haut-parleur) avant de lancer.
- Les sous-titres arrivent sur une **nouvelle piste vidéo**, au-dessus des autres. Chacun est un titre « Sous-titre
  (paroles) » : **double-clic** pour corriger le texte ou changer la police, la couleur, la taille ; on les déplace,
  rogne ou supprime comme les autres clips. **Annuler** retire tous les sous-titres d'un coup.
- Ils sont **incrustés** dans la vidéo exportée. Pour exporter sans eux, cachez leur piste (bouton de l'œil).
- La première fois, le modèle **Whisper large-v3-turbo** (OpenAI, licence MIT, 548 Mo) est téléchargé depuis
  Hugging Face (bouton dans la fenêtre, ou dans les Préférences, ou case de l'installateur). Ensuite, **tout se fait
  sur l'ordinateur**, rien n'est envoyé sur Internet. Le calcul passe par la carte graphique (NVIDIA, AMD ou Intel,
  avec Vulkan) quand c'est possible : quelques secondes par minute de parole ; sinon par le processeur (plus lent).

**Fichiers .srt** :

- **Sous-titres > Exporter les sous-titres (.srt)…** : fichier à envoyer avec la vidéo (YouTube, Vimeo…), qui
  permet de les afficher ou non. Seuls les sous-titres des pistes visibles sont écrits.
- **Sous-titres > Importer des sous-titres (.srt)…** : reprendre des sous-titres faits ailleurs ; ils sont posés sur
  une nouvelle piste, comme les sous-titres automatiques.
- On peut aussi poser un sous-titre à la main : **Montage > Ajouter un titre > Sous-titre (paroles)**.

**Karaoké** (paroles d'une chanson) : chaque mot se colore au moment où il est chanté.

- Dans **Sous-titres automatiques**, cocher **Karaoké** avant de créer les sous-titres : Pixane Video note le temps de
  chaque mot.
- Dans la même fenêtre, choisir la **couleur du texte** et la **couleur des mots dits** (karaoké) avant de créer.
- Pour un sous-titre déjà posé : **PROPRIÉTÉS > Karaoké**, et la **couleur des mots déjà dits** (jaune au départ).
- **Sous-titres > Couleurs des sous-titres…** : couleur du texte, du contour et des mots dits pour **tous** les
  sous-titres d'un coup (ceux de la piste du sous-titre choisi, sinon tous) ; une seule étape à annuler.
- Sans temps des mots (sous-titre écrit à la main, fichier .srt, ou texte corrigé avec un nombre de mots différent),
  les mots sont répartis sur la durée du sous-titre, selon leur longueur.
- Les temps suivent le clip : on peut le déplacer, le rogner ou le couper.
- Conseil : pour une chanson, Whisper reconnaît mieux la voix quand la musique n'est pas trop forte.

### Traduire les sous-titres

**Sous-titres > Traduire les sous-titres…** : choisissez la **langue des sous-titres** et la langue voulue
(**Traduire en**), puis **Traduire**. Les sous-titres traduits sont posés sur une **nouvelle piste**, aux mêmes temps et
dans le même style ; ceux d'origine sont cachés si la case est cochée (leur piste reste : l'œil de la piste les remontre).

- Chaque paire de langues utilise un modèle **Opus-MT** de l'université d'Helsinki (environ 110 Mo, licence Apache-2.0
  ou CC-BY-4.0), téléchargé une seule fois depuis Hugging Face ; ensuite tout se fait **sur cet ordinateur**.
- 24 langues de départ (dont français, anglais, allemand, espagnol, italien, néerlandais, polonais, russe, ukrainien,
  arabe, chinois, japonais, coréen…) et 19 d'arrivée. Sans modèle direct entre deux langues, la traduction passe par
  l'anglais (deux modèles).
- La traduction est automatique : relisez-la. Un sous-titre se corrige d'un double-clic.
- Pour un fichier de sous-titres traduit (YouTube…), exportez ensuite en .srt : seuls les sous-titres visibles sont
  écrits.

### Rechercher dans ce qui est dit

**Sous-titres > Rechercher dans ce qui est dit…** (**Ctrl+F**) : tapez un mot ou une phrase, la liste montre chaque
passage où il est dit, avec son temps. Un clic (ou **Entrée** pour le suivant) amène la tête de lecture **au mot
exact**. Les accents, les majuscules et la ponctuation ne comptent pas (« ete » trouve « été »).

- La recherche se fait dans les **sous-titres du montage** s'il y en a. **Écouter le montage** fait écouter la parole
  elle-même (Whisper, comme les sous-titres automatiques, sur cet ordinateur ; la langue est celle choisie pour les
  sous-titres) : le résultat est gardé tant que le montage ne change pas, la recherche est ensuite immédiate.
- **Poser un marqueur sur chaque résultat** : un marqueur nommé par le mot cherché, sur chaque passage trouvé (un seul
  Annuler les retire).
- La fenêtre reste ouverte à côté du montage pendant le travail.

## Fondus

- Chaque clip a un **fondu d'ouverture** et un **fondu de fermeture**, réglables dans **PROPRIÉTÉS** : durée, depuis
  / vers le **noir**, le **blanc** ou la **transparence** (on voit la piste du dessous), et « le son suit le fondu ».
- Deux genres en plus : **Flou** (l'image devient floue en s'assombrissant) et **Brûlure de film** (l'image se
  surexpose, comme une pellicule qui brûle, et finit en blanc chaud).
- Pour un **clip de son**, la **forme** du fondu : **linéaire** (gain constant, le volume change régulièrement),
  **puissance constante** (plus naturel à l'oreille, sans creux au milieu) ou **exponentiel** (le son disparaît
  surtout à la fin).
- Sur la ligne de temps, le clip choisi montre deux **petites poignées rondes** en haut de ses coins : les glisser
  vers l'intérieur règle la durée du fondu (une rampe en diagonale le montre sur le clip).

## Transitions

- Une transition se pose sur une **coupe** entre deux clips qui se touchent sur la même piste.
- Panneau **TRANSITIONS** (sous MÉDIAS ; cliquer sur son nom pour le déplier) : 17 transitions avec un aperçu. **Glisser** une transition sur
  une coupe, ou **double-cliquer** dessus pour la poser sur la coupe la plus proche de la tête de lecture.
- Les vignettes montrent la transition entre deux photos. **Passer la souris** dessus : la transition se joue. Elles ne
  bougent pas si les effets d'animation sont coupés dans Windows.
- **Affichage > Vignettes avec mes images** : les vignettes de TRANSITIONS prennent les deux clips de la coupe la plus
  proche de la tête de lecture, celles d'EFFETS prennent le clip choisi. Sans clip, les photos d'exemple restent.
- **Ctrl+D** (ou **Montage > Ajouter une transition**) : fondu enchaîné sur la coupe la plus proche (une seconde, ou la
  durée choisie pour les nouvelles transitions, voir plus bas).
- Transitions : fondu enchaîné, passage par le noir, passage par le blanc, volets (droite, gauche, bas, haut,
  diagonale), cercle, losange, portes, horloge, stores, glissements (gauche, droite, haut), zoom. Le son passe d'un
  clip à l'autre en fondu (une transition de son, en vert, se pose aussi sur la piste audio).
- Cliquer sur la transition (bande hachurée sur la coupe) pour changer son genre ou sa durée dans **PROPRIÉTÉS** ;
  pour la retirer, cliquer sur la **croix rouge ×** qui apparaît à son coin (ou **Suppr**, ou clic droit > Retirer).
  Tirer une des **poignées** de ses bords l'**agrandit** ou la **rétrécit** (elle reste centrée sur la coupe).
- **Taper la durée** : **double-clic** sur la transition dans la ligne de temps, puis taper la durée en secondes
  (« 1,5 »), en images (« 12 i ») ou en temps (« 1:12 » = 1 seconde et 12 images) ; ou dans **PROPRIÉTÉS > Durée**.
  Le bouton **Pour les nouvelles transitions aussi** (PROPRIÉTÉS) garde cette durée pour les transitions posées ensuite.
- La transition est toujours **centrée sur la jonction** (à cheval sur les deux clips). Elle
  utilise des **images en plus** des deux fichiers, de part et d'autre de la coupe. S'il en manque (clip utilisé
  jusqu'au bout du fichier), la dernière image du clip de gauche ou la première du clip de droite est **répétée**
  (PROPRIÉTÉS l'indique) : rogner un peu les clips l'évite. Une transition prend au plus la moitié de chaque clip.
  La durée du montage ne change pas.

### Transitions du son (terminer une vidéo en douceur)

Dans **TRANSITIONS** (et dans EFFETS > Transitions du son), trois vignettes vertes : **Son : gain constant**
(le volume change régulièrement), **Son : puissance constante** (le plus naturel à l'oreille) et **Son :
exponentiel** (le son disparaît surtout à la fin).
- Glissée sur la **fin** d'un clip (moitié droite) : le son **baisse jusqu'au silence**, idéal pour terminer une
  vidéo ou une musique. Sur son **début** (moitié gauche) : le son **monte** depuis le silence. Durée d'une
  seconde au départ, réglable dans PROPRIÉTÉS (Durée, Forme) ou avec la poignée ronde du clip.
- Glissée sur une vidéo : elle va à son **son lié**.
- Si un autre clip de son touche ce bord, c'est un **fondu croisé** entre les deux sons (gain constant ou puissance
  constante ; l'exponentiel n'existe que pour les fins et les débuts). Cliquer dessus pour changer sa forme dans
  PROPRIÉTÉS.
- Double-clic sur la vignette : fin du clip choisi.

## Panneau EFFETS

Sous TRANSITIONS, le panneau **EFFETS** réunit tous les effets, avec un aperçu : **Image** (lueur, VHS, flou…),
**Son** (écho, salle, téléphone…) et **Ouvertures et fins** (fondus). Un champ de recherche et une liste de choix
aident à trouver le bon.
- **Passer la souris** sur une vignette : l'image se voit sans l'effet, puis avec ; un fondu se joue. Les effets du son
  gardent leur onde dessinée.
- **Glisser** un effet sur un clip de la ligne de temps (le clip visé s'entoure de la couleur d'accent), ou
  **double-cliquer** dessus pour l'ajouter au clip choisi. Ses réglages s'ouvrent dans PROPRIÉTÉS.
- Un effet de l'image glissé sur un son (ou un effet du son sur une vidéo) va au **clip lié** du bon genre.
- Un fondu déposé sur la **moitié gauche** d'un clip devient son fondu d'**ouverture**, sur la **moitié droite** son
  fondu de **fin** (double-clic : fin). Durée d'une seconde s'il n'y en avait pas.

## Aperçu fluide : les copies allégées

**Qualité de la lecture** (liste sous l'aperçu, à côté du bouton Recadrer). Le choix est gardé d'une fois à l'autre.

- **Automatique** (réglage de base) : le plus fluide. Pendant la lecture, l'image est allégée (copies de 540 lignes, aperçu
  calculé plus petit), donc un peu floue.
- **Pleine** : toujours nette, à la taille du montage, avec les vidéos d'origine. Si l'ordinateur ne suit pas (4K, effets), la
  lecture **saute des images** mais ne devient pas floue. L'aperçu calculé prend plus de temps et de place.
- **1/2**, **1/4**, **1/8**, **1/16** : images 2 à 16 fois plus petites (en largeur et en hauteur), pour alléger. Les copies
  allégées ne servent que si elles sont au moins aussi nettes que ce choix (1/4 pour un montage 4K, 1/2 en 1080p).

Dès qu'on arrête, l'image est nette, et **l'exportation est toujours en pleine qualité**.

- Une vidéo **transparente** (titre de Pixane Motion, ProRes 4444, WebM…) a une copie allégée à part, qui garde sa
  transparence. Elle est faite en premier, en quelques secondes.
- Une vidéo 4K est lourde à lire : l'aperçu peut saccader. Pixane Video fabrique donc en arrière-plan une **copie
  allégée** (540 lignes, sans le son) de chaque grosse vidéo importée. Dès qu'elle est prête, l'aperçu la lit à la
  place de l'original **pendant la lecture** (en qualité Automatique). **À l'arrêt (pause), l'image est toujours en pleine qualité** : l'aperçu
  reprend les originaux et le montage complet, pour juger la netteté. Pendant qu'on déplace la tête de lecture, les copies
  allégées restent utilisées (rapide) ; une demi-seconde après, l'image passe en pleine qualité. L'avancement est montré en bas de la fenêtre (« Copies allégées : 1 à faire (45 %) »).
- **L'exportation utilise toujours les originaux** : la qualité du film n'est jamais réduite.
- **Affichage > Aperçu avec les copies allégées** : décocher pour voir les originaux dans l'aperçu (pour juger la
  netteté, par exemple).
- **Édition > Préférences > Aperçu** : copies pour les vidéos plus grandes que 1080p (réglage de base), pour toutes
  les vidéos plus grandes que 540p, ou jamais. Les copies sont rangées dans le dossier de travail
  (`travail\proxys`) et resservent d'une fois à l'autre ; **Vider le dossier de travail** les efface.
- La copie est faite par la carte NVIDIA quand elle est là, sinon par le processeur. Compter quelques minutes pour
  un clip 4K de 4 minutes ; on peut monter pendant ce temps.

## Reprendre un montage d'Adobe Premiere Pro

- Dans Premiere : **Fichier > Exporter > Final Cut Pro XML** (le plus complet) ou **Fichier > Exporter > EDL**.
- Dans Pixane Video : **Fichier > Importer un montage (Premiere : XML, EDL)…** et choisir le fichier. Les clips sont
  posés aux mêmes places, sur les mêmes pistes (après la fin du montage déjà ouvert), avec leurs fondus enchaînés.
  Les fichiers utilisés rejoignent MÉDIAS. **Annuler** (Ctrl+Z) retire tout l'import d'un coup.
- Les fichiers sont cherchés à leur chemin, sinon par leur nom à côté du fichier importé et dans les dossiers des
  médias déjà importés (utile pour une EDL, qui ne donne que le nom des clips).
- Ne sont pas repris : les effets, les titres, les changements de vitesse et le projet Premiere (.prproj, dont le
  format n'est pas publié). Le son d'une vidéo suit son image ; les sons seuls (musique…) vont sur des pistes audio à
  part.

## Continuer le montage dans un autre logiciel

- **Fichier > Exporter vers un autre logiciel (XML)…** écrit le montage en **Final Cut Pro XML**, un format que lisent Adobe
  Premiere Pro (**Fichier > Importer**) et DaVinci Resolve (**File > Import > Timeline**).
- **Restent modifiables** : les clips, coupes et pistes, les fondus enchaînés, les fondus d'ouverture et de fermeture,
  l'opacité, le zoom, la taille dans l'image, le volume et ses points, les marqueurs.
- **Le reste** (titres, effets, vitesse, éléments fusionnés, autres transitions, sons traités) n'existe que dans Pixane Video. Il
  peut être **calculé** en vidéos ProRes et en sons WAV, dans un dossier « … - éléments » à côté du fichier XML ; les titres
  gardent leur transparence. Ces fichiers sont gros : la place demandée est indiquée avant de commencer.
- Le fichier XML **cite** vos vidéos, il ne les contient pas : gardez-les à la même place.
- Les modes de fusion sont à remettre dans l'autre logiciel. Les fichiers .mkv et .webm sont signalés : beaucoup de logiciels ne
  les lisent pas.

## Exporter

- **Fichier → Exporter…** (**Ctrl+M**) ou le bouton **Exporter…** de la barre d'outils.
- À gauche, les **préréglages** : un clic remplit tous les réglages de droite. **Enregistrer…** garde vos réglages
  (logo compris) sous un nom, dans la liste ; **Supprimer** retire un préréglage à vous.
  **YouTube HDR** et **Télé HDR** apparaissent quand le montage contient une vidéo HDR ou un clip converti en HDR.
  - **YouTube** : MP4, H.264 haute qualité, son AAC 320 kb/s (aussi pour Vimeo, Facebook) ;
  - **Instagram / TikTok (vertical)** : MP4 en hauteur 1080 × 1920 (Reels, TikTok, Shorts) ; **Instagram (carré)** :
    1080 × 1080 ; un montage en largeur reçoit des bandes noires ;
  - **Famille (fichier léger)** : MP4 en H.265, fichier environ deux fois plus petit ;
  - **Archive (très haute qualité)** : MKV, H.265 très haute qualité, son FLAC sans perte (gros fichier) ;
  - **Pour un autre logiciel (ProRes)** : MOV en Apple ProRes 422 HQ, son PCM 24 bits, pour continuer le travail dans
    un autre logiciel de montage ou d'effets spéciaux (très gros fichier) ;
  - **Web ouvert (WebM)** : VP9 et Opus ; **AV1 (MKV)** : très bonne compression, calcul plus lent ;
  - **GIF animé** (480 pixels, sans son) ; **Suite d'images PNG** (une image par fichier, dans un dossier) ;
  - **Son seul (MP3)** et **Son seul (WAV)** : le son du montage sans l'image.
- **Comme le fichier d'origine** (sous les préréglages) : reprend le format, les codecs vidéo et son, le débit, la
  fréquence et les canaux du fichier vidéo le plus présent dans le montage ; la taille de l'image reste celle du montage
  (Montage > Réglages du montage).
- **Lumière et couleurs** (visible si le montage contient une vidéo HDR ou un clip converti en HDR) : **HDR10, comme l'original** (ou **HLG**) garde
  toute la lumière et les couleurs étendues, en 10 bits, pour un écran ou une télé HDR ; **Normal (SDR)** se lit partout :
  les lumières et les couleurs de la vidéo HDR sont ramenées en normal, en douceur. **Comme le fichier d'origine** coche le HDR si
  l'original l'est. Le HDR demande H.265 ou AV1 : le codec change tout seul. À la fin, le fichier est relu et la ligne
  d'EXPORTATIONS indique « HDR10 vérifié ». Une vidéo HDR porte une pastille **HDR10** ou **HLG** dans **MÉDIAS** (**10
  bits** : vidéo normale aux dégradés plus fins), et Pixane Video demande, à la première posée, si le montage passe en HDR.
  **Titres, bandeaux, photos et vidéos normales** peuvent être posés avec une vidéo HDR : ils sont convertis à
  l'exportation (leur blanc vaut 203 nits, la valeur conseillée), avec leurs effets, leurs fondus et leur transparence.
  Les **effets, réglages, fondus, transitions, modes de fusion**, images figées et le logo de la fenêtre Exporter sont
  calculés en HDR eux aussi ; un effet ne crée pas de lumière plus forte que l'écran de référence de la vidéo (1000 nits
  s'il n'est pas connu). Avec certains effets (vieux film, duotone, BD…), les lumières fortes et les couleurs très vives
  peuvent différer un peu de l'aperçu. Un texte ou un élément enlevé par l'IA
  et les plugins OpenFX marchent aussi (une couleur refaite par l'IA reste dans les couleurs d'un écran normal). HDR10 et HLG
  mélangés : tout sort en HDR10. L'aperçu et les vignettes montrent la version en couleurs normales.
- La fenêtre reprend les réglages de la dernière exportation. Si l'image exportée est **plus petite que le montage** (un
  montage en 4K exporté en 1080p), un message le dit, avec le bouton **Reprendre la taille du montage**. Un **débit
  fixe trop bas** pour la taille choisie est signalé aussi, avec un bouton pour mettre le débit conseillé. Rien n'est bloqué :
  exportez quand même si c'est voulu.
- **Pistes oubliées** : la fenêtre signale aussi, avant d'exporter, un montage où **aucun son** ne joue, les **pistes son
  coupées** et les **pistes image masquées** qui portent des clips (elles ne seront pas dans le fichier), et les **vidéos
  sans son** (aucun clip de son pendant qu'on les voit). Pour corriger : **Annuler**, puis le bouton du son ou de l'œil de
  la piste. Une piste image masquée qui n'est pas vide est redemandée au clic sur **Ajouter à la file d'exportation**
  (**Exporter quand même** ou **Revenir**). Les pistes vides et celles des caméras d'un montage multicaméra ne sont pas signalées.
- **Nom du fichier** : le nom du fichier vidéo le plus présent dans le montage est proposé (sinon celui du projet).
- **Artiste**, **Titre** et **Année** : trois cases écrites dans le fichier exporté (VLC, l'Explorateur et les lecteurs
  de musique les affichent). Elles sont proposées d'après le premier fichier posé : ce qu'il contient déjà, sinon son nom
  s'il est écrit « Artiste - Titre (Année) ». Une case vide n'est pas écrite. Elles sont gardées dans le projet. Pas
  possible pour un GIF, une suite d'images ou un son seul en AC3, E-AC3 ou DTS.
- **Une vidéo déjà faite** : **Fichier > Artiste, titre et année d'une vidéo…** (aussi le bouton **Artiste, titre,
  année…** des Informations sur le fichier) écrit ces trois cases dans une **copie**, en quelques secondes : l'image et
  le son sont repris tels quels, sans perte, et l'original n'est pas modifié.
- **APERÇU** (à droite) : l'image du montage telle qu'elle sera exportée (bandes noires si les proportions changent,
  logo compris) ; le curseur parcourt toute la vidéo, les boutons lisent la vidéo (sans le son), vont au début ou à la
  fin, ou avancent image par image (flèches du clavier ; **Espace** : lecture / pause).
- **Logo** (réglages vidéo) : la liste propose **Aucun logo**, vos **logos enregistrés** (par leur nom) et **Nouveau
  logo…** ; **Placer, régler…** reprend le logo choisi. La fenêtre du logo s'ouvre avec l'image du montage. Choisissez l'image (PNG à
  fond transparent conseillé), puis :
  - **glissez** le logo pour le placer (un clic ailleurs l'y amène), agrandissez-le ou rétrécissez-le par le **coin en
    bas à droite** ou la **roulette** ;
  - ou choisissez une **Position** toute faite (coins, bords, milieu, à 3 % du bord) et réglez la **Place** au pixel
    près (X, Y dans l'image exportée) ;
  - **Taille** (en % de la largeur de l'image, décimales possibles), **Opacité** (en %), **Fondu** (le logo apparaît
    doucement au début et disparaît doucement à la fin, en secondes).
  - Il est posé sur toute la vidéo exportée, à la même place quelle que soit la taille d'exportation, et gardé dans
    vos préréglages.
  - **Nom** : tapez un nom puis **Enregistrer** (ou **OK**) : le logo, avec sa place, sa taille, son opacité et son
    fondu, se retrouve ensuite dans la liste. Le même nom remplace l'ancien ; **Supprimer** le retire de la liste
    (l'image n'est pas effacée).
- À droite, **tous les réglages**, modifiables (le préréglage devient alors **Personnalisé**) :
  - **Fichier** : nom, dossier (retenu pour la fois suivante) et **format** : MP4, MOV, MKV, WebM, GIF, suite PNG, ou
    son seul (WAV, MP3, FLAC, M4A, Opus, AC3, E-AC3, DTS) ;
  - **Vidéo** : le **codec** (seuls ceux que le format accepte sont proposés : H.264, H.265, AV1, VP9, ProRes, FFV1,
    UT Video, Animation…), le **calcul** (automatique, carte NVIDIA, Intel Quick Sync ou processeur), la **taille de
    l'image** (celle du montage, 4K, 1440p, 1080p, 720p, 480p, vertical 9:16, carré 1:1 ou taille personnalisée) et
    la **qualité** : curseur de **qualité constante** (conseillé), **débit moyen** en Mb/s (taille du fichier connue
    d'avance : les passages qui bougent prennent un peu plus, les autres un peu moins) ou **qualité constante, débit
    maximal** (le curseur, sans jamais dépasser le débit donné : les passages simples restent légers, souvent le plus
    petit fichier) ; la **compression** (VP9, AV1, et H.264 / H.265 par la carte NVIDIA) : **Rapide**, **Meilleure**
    (2 passes : la vidéo est lue une première fois pour repérer les passages difficiles, qui reçoivent le débit en
    priorité ; plus belle à taille égale, ou plus petite à qualité égale ; calcul 2 à 4 fois plus long) ou **Maximale**
    (encore plus lent, gain faible) ; pour ProRes, la **variante** (Proxy, LT, 422, 422 HQ, 4444) ;
    *Pour des fichiers légers* : l'**AV1** en « Qualité constante, débit maximal » donne, à qualité égale, environ la
    moitié du poids du H.264 et se calcule vite (à condition que vos lecteurs lisent l'AV1) ; le **VP9** en
    « Meilleure » gagne environ 28 % de place par rapport à « Rapide » ;
  - **Son** : le codec (AAC, MP3, Opus, AC3, E-AC3, DTS, FLAC, PCM 16 ou 24 bits, ou pas de son), le débit, la
    fréquence (48 kHz pour la vidéo, 44,1 kHz pour la musique) et les canaux : stéréo, mono ou **5.1**.
- **AC3, E-AC3 et DTS** : sons de home cinéma, pour un ampli ou une télé (la plupart des navigateurs ne les lisent
  pas). AC3 et E-AC3 : MP4, MOV, MKV ou son seul. DTS : MKV ou son seul, en stéréo.
- **5.1** (AAC, Opus, AC3, E-AC3, FLAC, PCM) : les sons 5.1 du montage gardent leurs six canaux (avec le volume, les
  fondus et le mélange des pistes) ; un son stéréo reste à l'avant. L'aperçu et le niveau restent en stéréo. Exporté
  en stéréo, un son 5.1 est mélangé (la voix du centre est gardée).
- **Son d'origine, recopié sans perte** : proposé quand le son du montage vient d'un seul fichier et n'a pas été
  modifié (ni volume, ni fondu, ni vitesse, ni morceau enlevé au milieu, une seule piste de son) et que le format
  choisi accepte ce son. Le son n'est pas réencodé ; l'image, elle, peut être modifiée (titres, effets…).
- Le **résumé** en bas donne le fichier produit, les codecs, la taille de l'image et une **estimation de la taille du
  fichier**.
- **Enregistrer…** garde les réglages comme préréglage à vous (rubrique **MES PRÉRÉGLAGES**) ; **Supprimer** l'efface.
  Les derniers réglages utilisés sont repris à l'ouverture suivante.
- **Ajouter à la file d'exportation** : l'export se fait en arrière-plan, dans le panneau **EXPORTATIONS**
  (préréglage, taille de l'image et cadence, progression, temps écoulé, temps restant ; un trait de couleur à gauche :
  couleur d'accent pendant le calcul, vert une fois finie, rouge en cas d'échec). On peut continuer à monter pendant ce temps : c'est le montage tel qu'il était au
  moment du clic qui est exporté.
- **Démarrer** (en haut du panneau) : la file ne part pas toute seule, l'exportation ajoutée attend. **Démarrer** lance
  toute la file ; la flèche d'une ligne la lance en commençant par cette exportation. Ensuite elles passent l'une après
  l'autre, même celles ajoutées pendant le calcul. Une fois la file finie, la prochaine exportation attend de nouveau.
  Quand une exportation est ajoutée à une file à l'arrêt (la première, ou après une liste finie), une question propose
  de **Démarrer** tout de suite ou **Plus tard** ; « Ne plus poser la question » retient le choix, réglable ensuite dans
  **Édition > Préférences > Montage > Exportation ajoutée, file à l'arrêt** (demander, la lancer tout de suite, attendre
  « Démarrer »).
- **Arrêter** (carré, en haut du panneau) : arrête toute la file. **Finir ce fichier, puis arrêter** laisse le fichier en
  cours se terminer ; **Arrêter tout de suite** efface le fichier commencé, qui repartira de zéro. Rien n'est retiré :
  les exportations pas finies restent dans la liste et attendent **Démarrer**.
- **Carré** d'une ligne commencée : arrête seulement cette exportation. Pixane Video propose **Finir ce fichier, puis
  arrêter** (les suivantes attendent **Démarrer**) ou **Arrêter tout de suite** (le fichier commencé est effacé, la
  suivante commence). Si elle est en pause, il demande avant de perdre le travail déjà fait.
- Dans le panneau : le bouton **dossier** montre le fichier fini dans l'Explorateur ; la **croix** retire une ligne de la
  liste (avec une question si l'exportation n'est pas encore faite).
- **Pause** (bouton de la ligne) : le calcul s'arrête là où il en est et l'ordinateur est libéré ; **Reprendre** le
  continue au même endroit. **Tout en pause / Tout reprendre** (en haut du panneau) fait de même pour toute la file. Une
  exportation en attente mise en pause est sautée jusqu'à sa reprise. Pendant le calcul, Pixane Video propose d'abord
  **Finir ce fichier, puis pause** : le fichier en cours se termine et les suivants attendent (**Continuer la file**
  change d'avis avant la fin).
- **Modifier** (bouton réglages de la ligne) : rouvre la fenêtre d'exportation avec ses réglages (nom, dossier,
  préréglage, format, qualité, taille…). En attente : elle partira avec les nouveaux réglages ; **en cours** : elle repart de
  zéro ; **finie** ou en échec : elle est refaite (après **Démarrer** si la file est arrêtée). C'est toujours le montage tel qu'il était au moment de l'ajout.
- **Modifier le montage sur la ligne de temps…** (en bas de la fenêtre **Modifier**) : le montage de cette exportation
  revient sur la ligne de temps, même s'il n'avait jamais été enregistré. Votre montage en cours est **mis de côté**, puis
  rendu tel quel, avec ses annulations. Une barre au-dessus de l'aperçu propose **Mettre à jour l'exportation** (la ligne
  reprend le montage modifié et les réglages choisis) ou **Abandonner les changements**. Fermer Pixane Video ou ouvrir un
  autre projet pose d'abord la même question. Pour les exportations ajoutées à partir de cette version.
- **Refaire** (flèche ronde d'une ligne finie, en échec ou annulée) : relance la même exportation, avec le même montage
  et les mêmes réglages. Si le fichier existe, Pixane Video demande avant de le remplacer. Possible tant que la ligne est
  dans la liste (elle est vidée en fermant Pixane Video).
- **Nom déjà pris** : si une exportation de la file (pas encore finie) écrit déjà le même fichier, Pixane Video le dit
  avant l'ajout : **Renommer automatiquement** (« nom (2) »), **Garder ce nom** ou **Changer le nom moi-même**.
- **Enregistrer la file…** : les exportations pas finies vont dans un fichier **.pixfile** (leurs montages sont recopiés
  à côté, dans un dossier « …-montages ») ; **Ouvrir une file…** les remet dans la file, même des jours plus tard
  (**Démarrer** les lance ; celles qui étaient en pause le restent : **Tout reprendre** les lance).
- **La liste s'enregistre toute seule** à chaque exportation ajoutée, modifiée, retirée ou finie. Le bas du panneau dit où :
  dans le fichier **.pixfile** enregistré ou ouvert (il ne garde que ce qui reste à faire), sinon dans un fichier
  automatique. Les listes automatiques pas finies, même après **Quitter et tout arrêter**, sont proposées par **Ouvrir une
  file…** (les 10 dernières). Ouvrir une file pendant qu'une autre n'est pas finie l'ajoute à la première, sans changer
  le fichier ouvert.
- **Éteindre l'ordinateur quand toutes les exportations sont finies** (case sous la liste) : à cocher à chaque fois.
  Quand la dernière exportation est finie, une fenêtre compte une minute (**Ne pas éteindre** l'arrête), puis Pixane
  Video se ferme et l'ordinateur s'éteint. Un montage non enregistré est gardé par la sauvegarde automatique et proposé
  au démarrage suivant.
- **Garder les exportations finies dans la liste après la fermeture** (Édition > Préférences > Montage > Exportation,
  30 jours de base, réglable) : au démarrage suivant, même après l'extinction de l'ordinateur, les lignes finies sont
  encore là (avec leur date) pour **Refaire**, **Modifier…** ou **Modifier le montage sur la ligne de temps…**. Seul le
  petit montage de chaque ligne est gardé ; les fichiers exportés ne sont jamais effacés. Case décochée : la liste
  repart vide à chaque démarrage.
- Une **notification de Windows** prévient quand une exportation est finie (clic dessus : le fichier dans
  l'Explorateur). Quand toute la liste est finie, une seule notification le dit (avec le nombre de fichiers) et une
  **petite mélodie** sonne. Les deux se coupent dans **Édition > Préférences > Montage > Exportation**.
- **La liste d'exportation est gardée** : après une coupure de courant ou un plantage, Pixane Video propose au
  démarrage suivant de **reprendre** les exportations pas finies (celle qui était en cours recommence depuis le début ;
  les exportations déjà finies ne sont pas refaites). **Quitter et reprendre au prochain démarrage** fait de même ;
  **Quitter et tout arrêter** abandonne la liste.
- **Quitter pendant une exportation** : **Finir le fichier en cours, puis quitter** laisse ce fichier se terminer, puis
  Pixane Video se ferme tout seul ; les suivantes sont proposées au prochain démarrage. Une petite fenêtre montre
  l'avancement : **Ne plus quitter** revient au montage, **Quitter maintenant** n'attend pas la fin. Si l'exportation
  échoue, Pixane Video reste ouvert et le panneau dit pourquoi.
- Avec une **carte graphique** (NVIDIA ou Intel Quick Sync), le H.264 et le H.265 sont calculés par la carte (très
  rapide). Sans elle, le H.264 est calculé par le processeur (OpenH264) et le H.265 est remplacé par du H.264.
- Les encodeurs « x264 / x265 » ne sont pas fournis (licence GPL, incompatible avec la Licence Pixane).

## Barre d'outils à son goût

**Affichage → Personnaliser la barre d'outils…** (ou clic droit sur la barre du haut) : à gauche, toutes les commandes
des menus ; à droite, celles de la barre, dans l'ordre. **Ajouter →** (ou double-clic) met la commande choisie dans la
barre, **← Retirer** l'enlève, **Monter / Descendre** change sa place, **Ajouter un séparateur** sépare des groupes,
**Par défaut** remet la barre d'origine. Le choix est gardé, même en changeant de langue. Chaque commande a sa propre
icône : la barre ne montre que les icônes, le nom s'affiche en passant la souris dessus.

## Taille de l'interface et des icônes

- **Affichage → Taille de l'interface** : de 75 % (très compacte) à 200 %. Tout change ensemble (textes, icônes,
  boutons, panneaux), en plus de la mise à l'échelle de Windows. Utile sur un petit écran (85 % ou 75 %) ou un très
  grand écran (125 %, 150 %…). Le changement s'applique au **redémarrage** : Pixane Video propose de redémarrer tout
  de suite (en proposant d'abord d'enregistrer le projet).
- **Affichage → Taille des icônes des outils** : petites, normales, grandes ou très grandes ; tout de suite.

## Thème

**Affichage > Thème** : comme Windows, clair ou sombre ; le bouton soleil / lune bascule entre les deux. La couleur
d'accent est celle de Windows.

## Langue

**Affichage > Langue** (ou **Préférences > Affichage**) : comme Windows, ou une des langues proposées. Le français et
l'anglais sont complets ; d'autres langues, traduites par des utilisateurs, s'ajoutent d'elles-mêmes à la liste, avec leur
part traduite (« Nederlands — 87 % ») : un texte qu'elles n'ont pas encore s'affiche en anglais. Au premier démarrage,
Pixane Video prend la langue de Windows s'il l'a, sinon l'anglais. La nouvelle langue est utilisée au prochain démarrage.
Le guide et la licence restent en français ou en anglais (en anglais pour les autres langues).

### Traduire Pixane Video dans votre langue

Sans savoir programmer : **Préférences > Affichage > Traduire Pixane Video dans une autre langue** (cliquez sur ce
titre pour le déplier)

1. Choisissez votre langue, puis **Créer le fichier de traduction…** : un classeur Excel (.xlsx) à trois colonnes,
   Français, English et Traduction (sur fond jaune), qui s'ouvre aussi dans LibreOffice ou Google Sheets. Si la langue
   est déjà commencée, ce qui est fait est déjà dedans : vous complétez au lieu de repartir de zéro.
2. Remplissez la colonne **Traduction**. Gardez tels quels les repères **%1**, **%2**… (ils seront remplacés par un nom,
   un nombre…) et le **&** qui souligne la lettre d'un menu ; laissez la première ligne comme elle est (elle garde le code
   de la langue, par exemple « (nl — Nederlands) »).
3. **Charger une traduction pour l'essayer…** : Pixane Video relit le classeur, écarte les textes abîmés (un repère
   perdu, par exemple : il le dit), et propose de redémarrer. Votre langue s'affiche alors avec « (traduction en essai) »,
   **sur ce PC seulement**. **Retirer les traductions en essai** revient aux langues livrées.
4. Envoyez le classeur en pièce jointe d'une **Issue** sur la page GitHub de Pixane Video. Il sera ajouté dans une
   prochaine version, et vous figurerez d'office parmi les **aidants** (fenêtre « À propos » et page GitHub), sous le nom
   ou le pseudo que vous choisissez (jamais votre adresse e-mail). Un fichier à moitié rempli est utile aussi.

Seul l'auteur ajoute les traductions au logiciel : la licence ne permet pas de diffuser une version modifiée sous un
autre nom.

## Aide et mises à jour

Menu **Aide** (comme dans Pixane Photo) :

- **Guide de Pixane Video** : ce guide, dans sa propre fenêtre. Les chapitres sont à gauche ; la case **Rechercher
  dans le guide** (Ctrl+F) garde les chapitres qui contiennent le mot (sans tenir compte des accents) et le surligne.
- **Tutoriels** : des pas à pas illustrés, à suivre dans l'ordre ou un par un (avec la même recherche).
- **Raccourcis** (**F1**) : le guide, ouvert sur la liste des raccourcis.
- **Rechercher une mise à jour…** : demande à GitHub s'il existe une version plus récente et montre ce qui change
  (nouveautés, corrections). **Télécharger et installer** : la nouvelle version est téléchargée et vérifiée (elle doit porter la **signature de l'auteur** de la
  Suite Pixane, et le fichier doit être intact ; sinon rien n'est installé),
  Pixane Video demande d'enregistrer votre montage, se ferme, l'installe sans questions en gardant vos réglages, puis
  se rouvre. Pour une copie qui n'a pas été installée par l'installateur : **Télécharger** ouvre la page de la version.
  Rien d'autre n'est envoyé.
- **Vérifier les mises à jour au démarrage** : la même recherche, quelques secondes après le démarrage ; rien n'est
  montré si Pixane Video est à jour (décoché au départ).
- **Journal de fonctionnement…** : ce que fait Pixane Video, jour par jour (avec l'exportation et l'IA), dans
  `%LOCALAPPDATA%\Pixane\logs`. Il est **toujours actif** et note l'essentiel : démarrage et fermeture (version,
  Windows, langue, processeur, mémoire, carte graphique), ouvertures de projets, importations, exportations (durée,
  réussite ou échec), mises à jour, chaque message d'erreur affiché et les erreurs du moteur vidéo. Si le logiciel
  **plante**, ou si sa fenêtre **ne répond plus** pendant 10 secondes, il y écrit où en était chacun de ses fils de
  calcul. Gardé **60 jours et 50 Mo** au plus : les plus anciens jours partent seuls. **Rien de personnel**, même dans
  le fichier : les chemins, adresses (web, courriel, IP), noms entre guillemets, noms de fichiers, nom de votre compte
  et du PC sont remplacés par `<chemin>`, `<adresse>`, `<nom>` ; un projet est désigné par un repère anonyme
  (« projet #3fa2 »). **Rien n'est envoyé** tout seul.
  La fenêtre montre les lignes, la plus récente en haut, les **erreurs en rouge** et le détail en gris ; des cases
  par partie du logiciel (programme, projets, exportation, IA, assistant IA, mises à jour, lecture et médias),
  **Détail technique** et **Erreurs seulement** ; une période (aujourd'hui, 7, 30 ou 60 jours) et une recherche
  (Ctrl+F). La liste suit les nouvelles lignes en direct ; une ligne choisie s'affiche en entier en bas. Boutons :
  **Signaler un bug…**, **Copier les lignes affichées**, **Ouvrir le dossier**, **Fermer**.
  - **Mode dépannage** (case en bas) : note aussi le détail technique, jusqu'à la fermeture de Pixane Video :
    chaque commande lancée avec sa touche, son menu ou son bouton, et la réponse donnée aux questions ; chaque fichier
    importé ou exporté avec sa sorte, sa taille et sa durée (jamais son nom) ; les blocages de la fenêtre de plus
    d'1,5 seconde ; la mémoire utilisée toutes les 5 minutes ; les messages du moteur vidéo ; à l'activation,
    l'environnement et les réglages enregistrés. L'exportation et l'IA lancées pendant ce temps le suivent aussi. Sur
    une journée, le détail s'arrête à 25 Mo, pour ne jamais remplir le disque. À allumer quand un problème revient,
    puis refaire ce qui le provoque.
  - **Signaler un bug…** : prépare une fiche, en français ou en anglais selon la langue du logiciel : à compléter
    (résumé, étapes pour reproduire, résultat obtenu, résultat attendu, fréquence) et déjà remplie (tableau de
    l'environnement, réglages enregistrés, et le journal : les lignes affichées, sinon les 30 dernières minutes, dans
    des blocs repliables). La fiche est copiée dans le presse-papiers, puis la page « New issue » de GitHub s'ouvre
    avec le titre et la fiche déjà dedans. Si elle est trop longue pour l'adresse de la page, seules les dernières
    lignes du journal y sont : collez alors la fiche complète avec Ctrl+V. Relisez-la et cliquez vous-même sur
    « Create » (il faut un compte GitHub gratuit ; une Issue est visible par tous) : rien n'est envoyé sans vous.

**Où voir ce qui s'est passé ?** Aide > Journal de fonctionnement : cochez **Erreurs seulement** pour retrouver vite
un problème. **J'ai trouvé un bug** : allumez le mode dépannage, refaites ce qui provoque le problème, puis cliquez
sur **Signaler un bug…** (ou préparez un rapport pour l'auteur, ci-dessous, pour l'envoyer autrement).

- **Préparer un rapport pour l'auteur…** : un fichier .zip sur le **Bureau**, avec ce que vous écrivez (ce qui s'est
  passé, votre avis), la description du PC (Windows, processeur, mémoire, cartes graphiques et pilotes, écrans,
  logiciels Pixane installés) et les journaux des 7 derniers jours : logiciels de la Suite, installateurs, moteur IA.
  Ni vidéo, ni projet ; le nom de votre compte Windows et celui du PC sont remplacés. **Rien n'est envoyé** : ouvrez-le
  pour le lire, puis envoyez-le vous-même (courriel, messagerie, ou joint à une Issue sur GitHub).
- **À propos de Pixane Video** : version, auteur et licence, avec les boutons **Licence** (texte complet de la
  Licence Pixane), **Éléments tiers** (programmes et modèles d'autres auteurs, leur rôle et leur licence) et
  **Guide**.

## Raccourcis

| Action | Touche |
|---|---|
| Nouveau projet / ouvrir / enregistrer | Ctrl+N / Ctrl+O / Ctrl+S |
| Enregistrer sous | Ctrl+Maj+S |
| Fermer le projet | Ctrl+Maj+W |
| Importer des médias | Ctrl+I |
| Exporter | Ctrl+M |
| Préférences | Ctrl+, |
| Quitter | Ctrl+Q |
| Annuler / rétablir | Ctrl+Z / Ctrl+Y (ou Ctrl+Maj+Z) |
| Copier / coller le clip | Ctrl+C / Ctrl+V |
| Dupliquer le clip | Alt + glisser |
| Coller les effets | Ctrl+Alt+V |
| Supprimer le clip / supprimer et refermer l'espace | Suppr / Maj+Suppr |
| Ajouter un clip à la sélection (ou l'en retirer) | Ctrl + clic ou Maj + clic |
| Taper un temps | clic sur le temps sous l'aperçu, puis Entrée |
| Couper à la tête de lecture | Ctrl+K ou S |
| Ajouter un titre | Ctrl+T |
| Ajouter une transition | Ctrl+D |
| Délier l'image et le son | Ctrl+L |
| Lier les clips choisis | Ctrl+Maj+L |
| Fusionner les clips choisis | Ctrl+G |
| Défusionner | Ctrl+Maj+G |
| Image clé précédente / suivante | Alt+← / Alt+→ |
| Figer l'image | Maj+F |
| Magnétisme | N |
| Lecture / pause | Espace |
| Lire en arrière / arrêter / lire en avant (plus vite à chaque appui) | J / K / L |
| Image précédente / suivante (gardée enfoncée : de plus en plus vite) | ← / → |
| Une seconde en arrière / en avant | Maj+← / Maj+→ |
| Début / fin du montage | Début / Fin, ou ↑ / ↓ |
| Zoom avant / arrière sur la ligne de temps (autour de la souris ; souris ailleurs : de la tête de lecture) | Ctrl++ / Ctrl+-, Alt + molette |
| Faire défiler la ligne de temps (gauche / droite) | Molette |
| Monter / descendre dans les pistes | Maj + molette |
| Voir tout le montage | Ctrl+0 |
| Poser un marqueur | M |
| Marqueur suivant / précédent | Maj+M / Ctrl+Maj+M |
| Aperçu agrandi ; Échap pour revenir | F11, double-clic sur l'aperçu |
| Zoom dans l'aperçu ; déplacer l'image agrandie | Roulette ; glisser |
| Guide, sur les raccourcis | F1 |
| Rechercher dans ce qui est dit (montage) | Ctrl+F |
| Rechercher dans le guide (fenêtre du guide) | Ctrl+F |
| Enlever un texte / un élément : zoom | Molette |
| Enlever un texte / un élément : déplacer la vue | Bouton du milieu, ou Espace + glisser |
| Enlever un texte / un élément : taille du pinceau | Ctrl + molette |
<!-- /guide -->

## Questions fréquentes

### Mes vidéos sont-elles envoyées sur Internet ?
Non. L'IA tourne sur votre PC. Internet ne sert qu'à télécharger les modèles d'IA une fois, et à chercher les mises à jour si vous le voulez.

### Pourquoi est-ce une version « non finie » ?
Pixane Video est en cours de développement (versions 0.x). Il sert déjà à monter et exporter, mais des fonctions vont encore arriver ou changer. La première version finie sera la 1.0.0.

### J'ai une carte AMD ou Intel. Est-ce que ça marche ?
Oui. Le montage et l'exportation marchent avec toutes les cartes ; l'IA passe par DirectML ou Vulkan (NVIDIA, AMD, Intel), sinon par le processeur (plus lent).

### Pourquoi pas de x264 ni de x265 ?
Ils sont sous licence GPL, incompatible avec la licence de Pixane Video. Le H.264 et le H.265 sont calculés par la carte graphique (NVIDIA, Intel Quick Sync) ou par OpenH264.

### Comment changer la langue ?
Menu **Affichage > Langue**. Pixane Video l'applique au prochain démarrage.

### Comment traduire Pixane Video dans ma langue ?
**Préférences > Affichage > Traduire … dans une autre langue** (partie qui se déplie) : créez le classeur de traduction, remplissez la colonne
« Traduction » (Excel, LibreOffice ou Google Sheets), chargez-le pour l'essayer, puis envoyez-le en pièce jointe d'une
[Issue](../../issues/new). Il sera ajouté dans une prochaine version et vous figurerez parmi les aidants. Détails dans le
guide, partie [Traduire Pixane Video dans votre langue](#traduire-pixane-video-dans-votre-langue).

### Puis-je l'utiliser au travail ?
Oui, gratuitement, aussi en entreprise. Il est seulement interdit de le vendre, le louer ou l'intégrer dans une offre payante.

### Comment le désinstaller ?
Paramètres de Windows > Applications > Pixane Video.

## Aidants

Merci aux personnes qui aident Pixane Video. Chaque personne dont la traduction est ajoutée y figure d'office.

<!-- aidants -->
*Personne pour l'instant : envie de traduire Pixane Video dans votre langue ? Voir
[Comment traduire Pixane Video dans ma langue ?](#comment-traduire-pixane-video-dans-ma-langue-)*
<!-- /aidants -->

## Développer

Il faut Visual Studio Build Tools 2022 (C++), CMake, Qt 6.10 (msvc2022_64), vcpkg pour FFmpeg (version LGPL) et les autres bibliothèques, et MLT 7.42 compilé sans les modules GPL. Détails : [`dependances/LISEZMOI.md`](dependances/LISEZMOI.md).

- `compiler.cmd` : compile `build\Pixane Video.exe` (avec les DLL copiées à côté).
- `construire-installateur.cmd` : fabrique l'installateur (il faut [Inno Setup 7](https://jrsoftware.org/isdl.php)).
- `build\essai_montage.exe <vidéo>` : essais automatiques (avec `PIXANE_REGLAGES=<nom>`, ils ne touchent pas à vos réglages).
- `python outils\readme.py` : recopie le guide dans les README.

| Dossier | Rôle |
|---|---|
| `src` | Le programme (C++ / Qt 6 / MLT / FFmpeg) |
| `ressources` | Icône, langues, modèles de titres |
| `installateur` | Installateur Inno Setup |
| `docs` | Guides, tutoriels, feuille de route |
| `tests` | Essais automatiques |

## Licence

![Licence Pixane : gratuit, non commercial, modifiable](ressources/licence-pixane.png)

Pixane Video est publié sous la **Licence Pixane 1.3**, commune à tous les logiciels de la Suite Pixane — © 2026 Georges Christophe (chrypox). Le texte complet, seul à faire foi, est dans le fichier [`LICENSE`](LICENSE) (traduction anglaise : [`LICENSE.en.txt`](LICENSE.en.txt)). En résumé :

- **Gratuit** : utilisation libre et gratuite, aussi en entreprise et en interne ; interdit de le vendre, le louer ou l'intégrer dans une offre payante.
- **Partage** : copie et partage gratuits, avec la licence et le nom de l'auteur.
- **Modifications permises** : chacun peut modifier Pixane Video, publier sa version modifiée (« fork ») ou réutiliser son code, à condition de garder le nom de l'auteur, d'indiquer que la version est modifiée, et de la publier sous la même licence : elle reste donc gratuite et non commerciale.
- **Corrections** : proposées par une « Issue » (ticket) ou une demande de fusion ; l'auteur les intègre, en créditant leur auteur.
- **Droits d'autrui** : un élément qui ne respecterait pas une licence ou vos droits ? Écrivez à admin@chrypox.be.

Pixane Video utilise uniquement des composants compatibles (Qt et MLT en LGPL, FFmpeg en version LGPL, sans x264 ni x265). Les modèles d'IA restent sous leur propre licence. Liste complète : [`installateur/licences-tierces.txt`](installateur/licences-tierces.txt) et **Aide > À propos > Éléments tiers**.

**Règle de conduite** : [CODE_OF_CONDUCT.md](https://github.com/pixane-suite/.github/blob/main/CODE_OF_CONDUCT.md) · **Sécurité** (signaler une faille) : [SECURITY.md](https://github.com/pixane-suite/.github/blob/main/SECURITY.md) — communes à toute la Suite Pixane.
