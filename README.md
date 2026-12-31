<p align="center"><img src="ressources/pixane-video-256.png" alt="Pixane Video" width="128"></p>

# Pixane Video

**Français** · [English](README.en.md)

Fait partie de la **[Suite Pixane](https://github.com/pixane-suite)** : des logiciels gratuits qui se ressemblent et partagent le même moteur IA. Pixane Video est le deuxième, après [Pixane Photo](https://github.com/pixane-suite/photo).

> [!NOTE]
> **Utilisable, et encore amélioré à chaque version.** Pixane Video ouvre, monte et exporte vos vidéos du début à la fin. Des fonctions arrivent, d'autres peuvent changer, et il peut rester des défauts. La version **1.0.0** sera la première version complète. Gardez une copie de vos fichiers importants, et n'hésitez pas à signaler ce qui ne va pas (voir plus bas).

Logiciel de **montage vidéo** gratuit pour Windows, avec de l'intelligence artificielle **qui tourne entièrement sur votre PC**. Interface en français et en anglais. Pour tous les usages : clips musicaux et pochettes animées, vidéos pour les réseaux sociaux, vidéos de famille et de voyage, tutoriels et captures d'écran.

**Pour qui ?** Pixane Video est pensé pour celles et ceux qui débutent en montage, ou qui en ont peu l'expérience : les outils vont à l'essentiel, l'IA se charge du travail difficile, et l'aide explique chaque réglage pas à pas, avec 59 tutoriels illustrés. Pixane Video n'a pas la prétention de remplacer des programmes comme Premiere Pro, DaVinci Resolve ou Kdenlive, qui restent la référence pour un travail poussé : il veut rendre le montage vidéo accessible à tous.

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
- **Modifier dans Pixane Motion** : un clip s'ouvre dans Pixane Motion puis revient à la même place, sans toucher à la vidéo d'origine
- Modèles de titres (nom et fonction, lieu et date, réseaux sociaux, logo en 3D), **36 bandeaux**, bandeau « artiste et titre » avec logo pour les clips musicaux (styles Pixels, Vinyle, Onde sonore)
- **Karaoké** : les mots se colorent au moment où ils sont chantés ; **visualiseur audio** (barres, cercle, onde)

**Son**
- Volume, points de volume, niveau ; **égaliser le volume** (EBU R128) ; **baisser la musique sous la voix** automatiquement
- Égaliseur et compresseur par piste, **plugins audio VST3 et CLAP** ; **voix off** ; réduction du bruit de fond
- **Fin douce** : terminer une musique sans coupure ; **choix de la piste de son** d'un fichier qui en a plusieurs, canaux d'un 5.1 / 7.1 réglables un par un
- **5.1 créé à partir de la stéréo** à l'exportation, ou ajouté à des vidéos déjà finies sans toucher à l'image ; la stéréo d'origine reste dans le fichier

**Intelligence artificielle, sur votre PC**
- **Sous-titres automatiques** (Whisper), .srt, temps de chaque mot ; **traduire les sous-titres** (24 langues, Opus-MT) ; **rechercher dans ce qui est dit**
- **Détourer une personne** (sans fond vert)
- **Enlever la voix** d'une chanson ou garder seulement la voix (HT-Demucs)
- **Enlever un texte ou un élément** d'une vidéo (titre incrusté, logo, passant…), même s'il bouge (SAM 2.1 + LaMa) ; un titre immobile est enlevé lettre par lettre, le vrai décor entre les lettres est gardé ; finition par l'**IA vidéo** (Wan 2.1 VACE) pour une zone refaite sans tache ; **chercher les textes dans tout le clip** et les enlever en une fois, comparer **avant / après**, préparer le jour et calculer plus tard
- **Agrandir ×2 / ×4** une vidéo (Real-ESRGAN) et **ralenti fluide** par images inventées (RIFE)
- Choix de la **carte graphique** qui fait les calculs de l'IA et de la **puissance** utilisée ; le montage reste consultable pendant un calcul
- **Piloter Pixane Video par un assistant IA** (**Claude, Codex, Gemini CLI, LM Studio** branchés en un clic ; **Cursor, VS Code avec Copilot** et autres assistants compatibles MCP, à la main) : il lit le montage et le modifie, chaque changement peut être gardé ou refusé ; **IA > Ouvrir Claude Code** l'ouvre déjà branché

**Capture et exportation**
- Capture de l'écran, de la webcam et du micro ; **zoom qui suit la souris** à chaque clic et modèles **Repères** (flèche, cercle, encadré, clic) pour les tutoriels
- **Ouvrir une photo dans Pixane Photo** ou lui envoyer l'image affichée d'une vidéo
- **File d'exportation** en arrière-plan avec préréglages (YouTube, Instagram, TikTok, famille…) : MP4, MOV, MKV, WebM, GIF, suite PNG, son seul ; H.264, H.265, AV1, VP9, ProRes… par la carte graphique (NVIDIA, Intel Quick Sync) ou le processeur ; son stéréo ou 5.1 ; **volume final** réglé (-14, -16 ou -23 LUFS) pour que chaque vidéo sonne aussi fort
- File d'exportation lancée quand vous le voulez (**Démarrer**) : **pause et reprise**, **arrêter** toute la file ou un seul export, finir le fichier en cours avant de s'arrêter ou de quitter, **modifier** ou **refaire** un export fini, **liste enregistrée toute seule** pour la finir plus tard, nom déjà pris signalé ; **logo** placé à la souris ; notification et extinction du PC à la fin ; exportations finies gardées après la fermeture, **montage d'une exportation modifié sur la ligne de temps**
- **Qualité constante, débit maximal** et **compression en 2 passes** (VP9, AV1) pour des fichiers légers ; pistes coupées ou masquées et vidéos sans son signalées avant d'exporter ; **ménage automatique** du dossier de travail ; **temps de calcul annoncé** avant d'exporter
- **HDR10 et HLG** : une vidéo HDR est montée et exportée en vrai HDR 10 bits, fichier vérifié à la fin (préréglages YouTube HDR et Télé HDR), ou en couleurs normales sans devenir terne ; **Convertir en HDR** donne plus de lumière à une vidéo normale ; vidéo normale en **10 bits** (H.265, AV1, ProRes) pour des dégradés plus fins

**Confort**
- Interface en **français** et en **anglais**, **traduisible par chacun dans sa langue** (classeur Excel à remplir, essayé tout de suite) ; thème clair ou sombre, **police et taille du texte** au choix, taille de l'interface de 75 % à 200 % ; **occupation du PC** (processeur, carte graphique, mémoires) en bas de la fenêtre
- **Barre d'outils personnalisable** ; **dispositions des panneaux** enregistrées et remises d'un clic ; **journal de fonctionnement** sans rien de personnel et **Signaler un bug** (fiche GitHub préparée, rien n'est envoyé tout seul)
- Guide intégré avec recherche (F1) et **59 tutoriels** pas à pas illustrés ([premier tutoriel](../../wiki/Tutoriel-01-premier-montage))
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

**[Pixane Video pour Windows](../../releases)** (installateur 64 bits, `Pixane-Video-Setup-<version>-64bits.exe`, environ 90 Mo).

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

## Aide : guide, tutoriels, questions

Toute l'aide est dans le **[wiki de Pixane Video](../../wiki/Home)** :

- **[59 tutoriels illustrés](../../wiki/Tutoriels)**, pas à pas ;
- **Guide** : [Fenêtre et projets](../../wiki/Fenetre-et-projets) · [Importer et capturer](../../wiki/Importer-et-capturer) · [Monter](../../wiki/Monter) · [Son](../../wiki/Son) · [Fondus, transitions, vitesse](../../wiki/Fondus-transitions-vitesse) · [Effets et couleurs](../../wiki/Effets-et-couleurs) · [Titres et sous-titres](../../wiki/Titres-et-sous-titres) · [Intelligence artificielle](../../wiki/Intelligence-artificielle) · [Piloter par un assistant IA](../../wiki/Piloter-par-un-assistant) · [Aperçu fluide](../../wiki/Apercu-fluide) · [Exporter et échanger](../../wiki/Exporter) · [Préférences, apparence, aide](../../wiki/Preferences-et-aide) · [Raccourcis clavier](../../wiki/Raccourcis) ;
- **[Questions fréquentes](../../wiki/Questions-frequentes)**.

La même aide est dans le logiciel, avec une recherche : **Aide > Guide de Pixane Video** et **Aide > Tutoriels**.

## Aidants

Merci aux personnes qui aident Pixane Video. Chaque personne dont la traduction est ajoutée y figure d'office.

<!-- aidants -->
*Personne pour l'instant : envie de traduire Pixane Video dans votre langue ? Voir
[Comment traduire Pixane Video dans ma langue ?](../../wiki/Questions-frequentes#comment-traduire-pixane-video-dans-ma-langue-)*
<!-- /aidants -->

## Développer

Il faut Visual Studio Build Tools 2022 (C++), CMake, Qt 6.10 (msvc2022_64), vcpkg pour FFmpeg (version LGPL) et les autres bibliothèques, et MLT 7.42 compilé sans les modules GPL. Détails : [`dependances/LISEZMOI.md`](dependances/LISEZMOI.md).

- `compiler.cmd` : compile `build\Pixane Video.exe` (avec les DLL copiées à côté).
- `construire-installateur.cmd` : fabrique l'installateur (il faut [Inno Setup 7](https://jrsoftware.org/isdl.php)).
- `build\essai_montage.exe <vidéo>` : essais automatiques (avec `PIXANE_REGLAGES=<nom>`, ils ne touchent pas à vos réglages).
- `python outils\wiki.py <dossier>` : fabrique les pages du wiki depuis `docs`.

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
