// Captures d'écran des tutoriels (outil de fabrication, jamais utilisé par l'utilisateur) : le logiciel joue un
// scénario (json) et se photographie lui-même, avec des cadres numérotés. L'écran de l'ordinateur n'est jamais capturé.
// PIXANE_TUTO=<scénario.json> PIXANE_TUTO_SORTIE=<dossier> PIXANE_TUTO_VIDEOS=<dossier> et PIXANE_REGLAGES=<nom>
// (obligatoire : réglages à part). Commandes du scénario : voir outils/tutos/LISEZMOI.md.
#pragma once

class Fenetre;

namespace tutoscaptures {

bool demande();              // les variables sont là
void preparer(Fenetre *f);   // avant show() : fenêtre hors de l'écran, sans prendre la main
void jouer(Fenetre *f);      // après show() ; ferme le logiciel à la fin (code 1 s'il y a eu une erreur)

} // namespace tutoscaptures
