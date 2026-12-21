// Enlever un texte d'une vidéo (pixane-ia reperer / texte) : voir ia_texte.cpp.
#pragma once

int reperer(int argc, wchar_t **argv);
int enleverTexte(int argc, wchar_t **argv);
int suivreElement(int argc, wchar_t **argv);
// pixane-ia controle <vidéo> <couche.texte> [<couches d'avant>…] : écrit <couche.texte>.controle (voir ia_controle.inc)
int controlerTexte(int argc, wchar_t **argv);
