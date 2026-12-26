# Modifications des bibliothèques

Pixane Video utilise MLT 7.42.0 (LGPL 2.1) avec quelques petites corrections, dans `mlt-pixane.patch` :

- dans `producer_avformat.c`, vérifier que le fichier est ouvert avant de lire sa rotation.
  Sans cela, MLT plante quand il a fermé un fichier (cache des fichiers ouverts plein) puis le relit.
- dans `producer_avformat.c`, ne pas dépasser la dernière image d'un clip (`pixane.debut`, `pixane.fin`, posés par le
  filtre `pixane_bornes`). Sans cela, une vidéo plus lente que le montage montre un instant l'image d'après la coupe.
- dans `consumer_rtaudio.cpp`, équilibrer COM quand l'objet RtAudio est détruit par un autre fil que celui qui l'a
  créé. Sans cela, Pixane Video plante à la fermeture (Qt libère des objets de Windows déjà détruits).
- dans `consumer_avformat.c`, déclarer `getcwd` sous Windows (`<direct.h>`). Sans cela, l'encodage en 2 passes
  plante à la fin (adresse tronquée).
- dans `consumer_avformat.c`, écrire la luminosité de référence du HDR10 (`pixane.mastering`, `pixane.cll`).
- dans `filter_avdeinterlace.c`, laisser passer les images 10 et 16 bits. Sans cela, elles sont ramenées en 8 bits.
- dans `filter_swscale.c`, montage HDR : une image RVB redimensionnée garde ses couleurs.
- dans `loader.ini`, poser le filtre `pixane_hdr_normal` (le nôtre) sur chaque fichier ouvert : vidéo HDR en couleurs normales.

Pour l'appliquer : `patch -p1 < mlt-pixane.patch` dans le dossier des sources de MLT, puis compiler.

# whisper.cpp (MIT)

whisper.cpp 1.9.5, avec `whisper-pixane.patch` : le calage précis des mots (DTW) fonctionne aussi avec `flash_attn`
(seul le passage de calage utilise l'attention ordinaire ; le texte reconnu ne change pas), et un passage trop court ne
fait plus échouer le calcul. Sans cette retouche, les sous-titres ne seraient pas coupés aux bons endroits.

Pour l'appliquer : `git apply whisper-pixane.patch` dans le dossier des sources de whisper.cpp, puis compiler.
