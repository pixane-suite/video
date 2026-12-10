# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.20.0** (03/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.20.0 jusqu'à la prochaine publication.

## Nouveautés
- **Projets Pixane Motion (.pixmot)** : importés comme une vidéo (calculés par Pixane Motion en ProRes 4444, transparence et son gardés), « Ouvrir dans Pixane Motion » et « Mettre à jour depuis Pixane Motion » (clic droit dans MÉDIAS) ; « Réglages Pixane Motion » : texte, couleurs, valeurs publiées par la composition et
  durée (début et fin protégés), sans ouvrir Pixane Motion.
- Journal de bord (Aide > Ouvrir le dossier des journaux) : ce que fait le logiciel, ses erreurs, et en cas de plantage ou de fenêtre figée, où il en était ; un fichier par jour, gardé 14 jours, rien n'est envoyé.
- Enlever un texte ou un élément : finition par l'IA vidéo (Wan 2.1 VACE, moteur IA de la Suite) : zone refaite sur toute une suite d'images, sans rectangle flou ni tache, grain d'origine reposé ; mode rapide au choix ; modèles (environ 11 Go) dans « Installer le moteur IA ».
- Liste d'exportation gardée : après une coupure du PC ou un plantage, les exportations pas finies sont proposées au démarrage suivant ; « Quitter et reprendre au prochain démarrage ».
- File d'exportation en couleurs : en cours (couleur d'accent), finie (vert), en échec (rouge).
- Exportation : logos enregistrés sous un nom (place, taille, opacité, fondu), choisis dans une liste ; « Nouveau logo… ».
- Fin de la liste d'exportation : une notification pour toute la liste et une petite mélodie (réglable dans les Préférences).
- Exportations : notification de Windows à la fin (Préférences > Montage) ; case « Éteindre l'ordinateur quand toutes les exportations sont finies » sous la liste (une minute pour annuler).
- Aperçu en pleine qualité à l'arrêt (originaux, montage complet) ; copies allégées et passages calculés seulement pendant la lecture.
- Calcul de l'aperçu des passages chargés actif d'origine (après les copies allégées), pastille dans la barre d'état ; le choix est retenu.

- **Logo à l'exportation** : choisi, placé à la souris, agrandi ou rétréci sur l'image du montage, posé sur toute la vidéo  ; position toute faite (coins, bords, milieu), place au pixel près, taille en %, opacité, fondu au début et à la fin ; gardé dans les préréglages personnels.
- **Fenêtre d'exportation** : aperçu de la vidéo telle qu'elle sera exportée (grande image, lecture, image par image, curseur sur toute la durée), temps écoulé dans le panneau EXPORTATIONS, bouton « Comme le fichier d'origine » (format, codecs, débit, son, taille), nom du premier fichier posé proposé.
- **Réglages du montage** (Montage > Réglages du montage…, et à chaque nouveau projet) : taille de l'image et cadence choisies dans des préréglages (HD, UHD 4K 3840 × 2160, 4K cinéma, 2K, 720p, vertical, carré, portrait) ou à la main ; « Automatique » garde l'ancien comportement. Question ajuster / remplir / taille d'origine pour les clips déjà posés ; ligne « Montage » dans PROJET (double-clic = réglages). **Fermer le projet** (Ctrl+Maj+W).
- **Ligne de temps** : choisir plusieurs clips (Ctrl + clic ou Maj + clic) pour les supprimer ou les déplacer ensemble ; taper un temps au clavier (clic sur le temps sous l'aperçu) ; la piste cliquée devient la piste choisie, où vont les titres.
- **Effets** : retourner l'image (miroir de gauche à droite, tête en bas) ; nombres à virgule dans les réglages des effets (recadrage, zoom, position, rotation, opacité…).
- **Effets du son** (clip de son > EFFETS AJOUTÉS) : écho, salle, téléphone, vieille radio, graves, aigus, basses profondes, clarté, moins de sifflantes, compresseur, stéréo élargie, chorus, flanger, phaser, trémolo, vibrato, son qui tourne, son abîmé. **Forme des fondus du son** : linéaire, puissance constante, exponentiel.
- **Panneau EFFETS** (sous TRANSITIONS) : effets de l'image, du son et fondus, avec aperçu, recherche et genres ; à glisser sur un clip ou double-cliquer. **Nouveaux fondus** : Flou et Brûlure de film.
- **Menu IA** (comme dans Pixane Photo) : toutes les fonctions d'intelligence artificielle réunies (sous-titres, traduction, recherche dans la parole, enlever un texte / un élément, détourer, recadrage automatique, voix et musique, réglages de l'IA).
- **Couleurs des sous-titres** : couleur du texte et des mots dits (karaoké) dans Sous-titres automatiques ; Sous-titres > Couleurs des sous-titres… pour tous les sous-titres d'un coup (texte, contour, karaoké).
- **PROJET** : une couleur par sorte de fichier (vidéo, son, image), comme sur la ligne de temps.
- **Transitions du son** (TRANSITIONS et EFFETS) : gain constant, puissance constante, exponentiel ; sur la fin d'un clip (le son baisse jusqu'au silence), son début, ou une coupe entre deux sons (fondu croisé).
- **Transitions sur la ligne de temps** : croix × sur la transition choisie pour la retirer d'un clic, poignées visibles sur ses bords pour l'agrandir ou la rétrécir.

- **Informations sur le fichier** (clic droit sur un clip, dans MÉDIAS ou PROJET) : format, codecs, taille, images par seconde, couleurs et HDR, pistes de son, sous-titres, chapitres, appareil ; à copier ou enregistrer en .txt.
- **Dupliquer un clip par Alt + glisser** : une copie posée où l'on lâche, l'original reste.
- **Polices ajoutées à chaud** : une police installée pendant que Pixane Video est ouvert apparaît tout de suite dans les listes.
- **Qualité de l'aperçu** (sous l'aperçu) : pleine, 1/2, 1/4, 1/8 ou 1/16, pour une lecture fluide avec des effets lourds ou de la 4K.
- **Flèches** : ← / → gardées enfoncées vont de plus en plus vite ; Maj+← / → : une seconde ; ↑ : début, ↓ : fin.
- **Durée des transitions tapée** : double-clic sur une transition (secondes, images ou temps) ; « Pour les nouvelles transitions aussi » garde la durée.
- **Barre d'outils personnalisable** (Affichage ou clic droit sur la barre) : ajouter les commandes les plus utilisées, les ranger, séparateurs, retour par défaut.
- **Images clés des effets ajoutés** (lueur, VHS, postériser…) ; Alt+← / Alt+→ pour aller d'une image clé à l'autre.
- **Ctrl+Z après Fermer / Nouveau / Ouvrir** : rouvre le projet fermé tel qu'il était, avec son historique d'annulation.
- **Lier les clips choisis** (Ctrl+Maj+L) : image, son ou plusieurs clips reliés se déplacent, se coupent et se rognent ensemble.
- **File d'exportation** : pause et reprise (le calcul s'arrête vraiment), « Tout en pause » ; **Modifier** une exportation (en attente, en cours ou finie) ; nom déjà pris dans la file signalé (renommer automatiquement) ; **Enregistrer la file…** / **Ouvrir une file…** pour finir plus tard.
- **Titres de Pixane Motion** (Montage) : les modèles enregistrés dans Pixane Motion, en vignettes ; posés à la tête de lecture sur une piste libre, leurs textes et couleurs réglés tout de suite.

## Corrections
- Enlever un texte avec la finition par l'IA vidéo : la barre restait plusieurs minutes au même pourcentage (par exemple 80 %) pendant chaque morceau ; elle avance maintenant pendant le calcul.
- Pixane Video pouvait se bloquer (fenêtre figée) en mettant en pause ou en modifiant le montage pendant la lecture, surtout en 4K : corrigé (défaut de la bibliothèque de lecture MLT et ordre de la pause).
- Un plantage de Pixane Video arrête aussi l'exportation et le calcul des copies allégées en cours (ils continuaient seuls en arrière-plan).
- Exportation d'une vidéo 4K en 1080 (ou plus petit) : environ 3 fois plus rapide ; elle n'est plus plus lente qu'en 4K (réduction des images faite sur tous les cœurs).
- File d'exportation : chaque ligne montre aussi la taille de l'image et la cadence (ex. 1920 × 1080 · 25 i/s).
- Fenêtre d'exportation : s'agrandit d'elle-même (dans la limite de l'écran) pour que tous les réglages se voient sans faire défiler, aussi quand un format ou un codec ajoute des lignes.
- Exportation et aperçu jusqu'à 4 fois plus rapides quand une vidéo n'a pas les proportions du montage (ex. 3490 × 2160 dans un montage 3840 × 2160) : image posée au centre au lieu d'être redessinée (résultat identique).
- Le calcul de l'aperçu s'arrête pendant les exportations (il les ralentissait).
- Aperçu calculé (Montage > Calculer l'aperçu des passages chargés) bien plus rapide avec des vidéos 4K : il part des copies allégées (4 s de montage 4K : 6,4 s → 0,85 s).
- **Taille du montage changée** (Montage > Réglages du montage) : la taille affichée en bas à droite suit (elle gardait l'ancienne).
- **Exportation « Comme le fichier d'origine »** : garde la taille du montage (codecs, débit et son repris du fichier).
- **Aperçu plus fluide avec un clip recadré** (par exemple le même clip recadré au-dessus de lui-même) : posé d'un bloc, sans examiner chaque pixel (montage 4K : 24 → 27 images/s, clip seul 35 → 39).
- **Aperçu** : quand on enlève le dernier clip, l'aperçu reste noir (il devenait blanc).
- **Enlever un élément (IA)** : la partie inventée (jamais visible, par exemple le chemin devant une personne suivie par la caméra) est plus nette : le petit détail est repris de la vraie image autour.
- **Enlever un élément qui bouge (IA)** : avec le moteur IA de la Suite, la partie inventée est redessinée en haute définition par Flux Fill (vrais pavés, arbres nets au lieu d'un flou « aquarelle ») ; moteur démarré tout seul, caché, au besoin ; réglage dans Préférences > Intelligence artificielle. **IA > Installer le moteur IA…** (et case de l'installateur) : installe le moteur commun de la Suite (ComfyUI + Flux Fill, ~19 Go, reprise possible) ou n'ajoute que ce qui manque à celui de Pixane Photo / ComfyUI. Pastille « Moteur IA » en bas à gauche (comme dans Photo).
- **Fondu croisé du son** : quand un clip était utilisé jusqu'au bout de son fichier, le son était coupé net au milieu de la transition ; il fond maintenant vraiment.
- **Aperçu plus fluide avec zoom / position / rotation** (par exemple un fond flou agrandi) : notre propre filtre, sur tous les cœurs, sans agrandir l'image d'abord ; un montage « fond flou » 1080p passe de 19 à 53 images par seconde.

- **Exportation bien plus rapide** : plusieurs images calculées en même temps, titres et sous-titres posés directement sur la zone du texte (montage 4K avec karaoké : 17 min 33 s → 2 min 46 s) ; flou fort calculé sur l'image réduite, clips avec effets posés sans second calcul. L'aperçu en profite aussi.
- **Aperçu vidé** : en fermant le projet ou en vidant le montage, l'aperçu ne garde plus la dernière image.
- **Changer la taille du montage** : l'aperçu garde maintenant la nouvelle taille (bandes noires visibles tout de suite).
- **Vidéo noire avant la fin du clip** (vidéos à 29,97 / 30 i/s avec copies allégées) : les copies allégées sont rouvertes quand la cadence du montage change.
- **Durée dans MÉDIAS** et clip pendant le glisser trop courts pour les vidéos qui ne sont pas à 25 i/s.
- **Titre ajouté** : il ne coupe plus la vidéo de V2 ; il va sur la piste choisie, ou la première libre au-dessus.
- **Vignettes des clips** : elles ne débordent plus sur les noms des pistes quand on fait défiler.
- **Règle de temps** : le temps est centré au-dessus de son repère, avec des petits repères réguliers tout le long (plus facile de voir où commence un clip).

- **Exportation bloquée vers 66 %** avec les longs titres animés (karaoké, sous-titres…) en 4K : chaque image du titre était ouverte à part et remplissait la mémoire ; elles sont maintenant lues une à une, au moment voulu.

- **Aperçu bien plus fluide** pour les grandes vidéos (4K) : un clip sans effet est pris tel quel, l'image est calculée sur plusieurs cœurs pendant la lecture (environ 15 → 60 images par seconde sur un clip 4K VP9).

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
