# Modifications des bibliothèques (LGPL)

Pixane Video utilise MLT 7.42.0 (LGPL 2.1) avec une petite correction :

- `mlt-pixane.patch` : dans `producer_avformat.c`, vérifier que le fichier est ouvert avant de lire sa rotation.
  Sans cela, MLT plante quand il a fermé un fichier (cache des fichiers ouverts plein) puis le relit.

Pour l'appliquer : `patch -p1 < mlt-pixane.patch` dans le dossier des sources de MLT, puis compiler.
