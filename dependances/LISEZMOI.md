# Modifications des bibliothèques (LGPL)

Pixane Video utilise MLT 7.42.0 (LGPL 2.1) avec deux petites corrections, dans `mlt-pixane.patch` :

- dans `producer_avformat.c`, vérifier que le fichier est ouvert avant de lire sa rotation.
  Sans cela, MLT plante quand il a fermé un fichier (cache des fichiers ouverts plein) puis le relit.
- dans `consumer_rtaudio.cpp`, équilibrer COM quand l'objet RtAudio est détruit par un autre fil que celui qui l'a
  créé. Sans cela, Pixane Video plante à la fermeture (Qt libère des objets de Windows déjà détruits).

Pour l'appliquer : `patch -p1 < mlt-pixane.patch` dans le dossier des sources de MLT, puis compiler.
