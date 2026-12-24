// Filtres MLT écrits pour Pixane Video (le filtre « volume » de MLT est dans un module GPL, non utilisé).
// Enregistrés au démarrage du moteur, dans le logiciel ET dans pixane-export.exe :
//   pixane_fondu  : image mélangée vers une couleur (noir, blanc…) ou rendue transparente.
//                   « niveau » (animable) : 1 = image normale, 0 = couleur pleine (ou transparence totale) ;
//                   « couleur » = #rrggbb ; « mode » = couleur | alpha.
//   pixane_volume : son multiplié par « gain » (animable, 0 à 4), sans à-coups (gain lissé dans l'image).
//   pixane_niveau : mesure le son sans le changer ; crête de chaque canal écrite dans la trame
//                   (« pixane.niveau.0 », « pixane.niveau.1 », 1 = maximum), pour l'indicateur de niveau.
//   pixane_detourage : rend transparent ce qui n'est pas la personne (masques calculés par pixane-ia).
//   pixane_defile : fait glisser le texte d'un générique ou d'un bandeau (dessiné une seule fois).
//   pixane_visualiseur : barres (cercle, onde…) dessinées d'après le spectre des sons (visualiseur audio).
#pragma once

namespace Mlt {
class Repository;
}

void enregistrerFiltresPixane(Mlt::Repository *depot);

// Exportation en HDR (pixane-export seulement) : les pistes sont superposées en 10 bits. Jamais mis dans un
// montage normal, dont le calcul ne change pas.
void activerHdr(bool oui, bool hlg = false);

// Avertissements et erreurs de MLT (et de FFmpeg par MLT) écrits dans le journal de bord (journal_bord.h).
void journalMlt();
