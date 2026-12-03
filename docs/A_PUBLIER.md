# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.19.0** (02/12/2026, pré-version « non finie », première version signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.19.0 jusqu'à la prochaine publication.

## Nouveautés

- **Effets ajoutés** (PROPRIÉTÉS > EFFETS AJOUTÉS > Ajouter un effet…) : 31 effets à empiler, avec une galerie qui les montre sur l'image du clip : lumière (lueur, diffusion, fuite de lumière, rayons, halo d'objectif), flou (mouvement, radial, tournant, maquette), déformation (vagues, ondulation, tourbillon, fisheye, miroir, kaléidoscope, caméra qui tremble, mirage), style (pixeliser, demi-teinte, bande dessinée, crayon, postériser, relief, contours néon, peinture à l'huile), rétro (VHS, vieux film, vieil écran de télé, RVB décalé, duotone, noir et blanc argentique).
- Flou plus rapide (calculé sur tous les cœurs du processeur).
- **Plugins OpenFX** : les effets d'autres éditeurs (fichiers .ofx.bundle, installés dans le dossier OpenFX de Windows ou dans le dossier « Plugins OpenFX » des Préférences) apparaissent dans Ajouter un effet, avec leurs réglages, dans l'aperçu et à l'exportation.
- **Rechercher dans ce qui est dit** (Sous-titres, Ctrl+F) : un mot ou une phrase, trouvé dans les sous-titres ou dans la parole du montage (écoutée une fois par Whisper), la tête de lecture va au mot exact ; marqueurs sur les résultats.
- **Traduire les sous-titres** (Sous-titres) : 24 langues de départ, 19 d'arrivée (modèles Opus-MT de l'université d'Helsinki, téléchargés à la demande, calcul sur l'ordinateur), sur une nouvelle piste au même style ; passage par l'anglais si besoin.
- **Carte graphique pour l'IA** (Préférences > Intelligence artificielle) : choisir la carte qui fait les calculs de l'IA sur un ordinateur à plusieurs cartes, ou le processeur seul ; en automatique, celle qui a le plus de mémoire vidéo (avant : toujours la première).
- **Réduire le bruit de l'image** (effets du clip, 0 à 100) : enlève le fourmillement des vidéos filmées dans le noir et les défauts de compression (filtre fftdnoiz de FFmpeg).
- **Packs Pixane** (Fichier > Packs Pixane…) : ajouter ou créer des packs (.pixpack) de LUT, animations Lottie, vidéos d'effets et modèles de titres ; LUT proposées par le bouton LUT, modèles dans « Modèles de titres ».
- **Plugins audio VST3 et CLAP** (égaliseur de la piste) : effets de son d'autres éditeurs, dans l'ordre choisi, avec leur fenêtre (ou des curseurs), gardés dans le projet et utilisés à l'exportation ; recherche et réglage dans un programme à part (pixane-plugins).
## Corrections

- Boutons principaux (orange) : le texte en gras n'est plus coupé (« Ajoute… »).

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
