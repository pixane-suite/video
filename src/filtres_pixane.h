// Filtres MLT écrits pour Pixane Video (le filtre « volume » de MLT est dans un module GPL, non utilisé).
// Enregistrés au démarrage du moteur, dans le logiciel ET dans pixane-export.exe :
//   pixane_fondu  : image mélangée vers une couleur (noir, blanc…) ou rendue transparente.
//                   « niveau » (animable) : 1 = image normale, 0 = couleur pleine (ou transparence totale) ;
//                   « couleur » = #rrggbb ; « mode » = couleur | alpha.
//   pixane_volume : son multiplié par « gain » (animable, 0 à 1), sans à-coups (gain lissé dans l'image).
#pragma once

namespace Mlt {
class Repository;
}

void enregistrerFiltresPixane(Mlt::Repository *depot);
