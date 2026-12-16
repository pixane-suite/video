// Journal de fonctionnement, partie Qt (fenêtres) : messages de Qt, surveillance de la fenêtre, fil des actions,
// fenêtre « Journal de fonctionnement » (Aide) avec le mode dépannage et « Signaler un bug… ».
// Même fichier dans Pixane Video et Pixane Motion.
#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include <functional>

class QWidget;

namespace jb {

void installerQt();                      // messages de Qt dans le journal (détail en mode dépannage)
// Fil qui surveille la fenêtre : si elle ne répond plus depuis « secondes », écrit où en est chaque fil (une fois par
// blocage), puis la durée du blocage quand elle répond de nouveau. En mode dépannage : aussi les petits blocages
// (plus d'1,5 s) et la mémoire utilisée toutes les 5 minutes. À appeler depuis le fil principal.
void chienDeGarde(int secondes = 10);
// Fil des actions (mode dépannage) : chaque commande avec sa touche, son menu ou son bouton, et la réponse donnée
// aux questions ; toujours : chaque message d'erreur affiché.
void suivreActions(QWidget *fenetre);
void ouvrirDossier();                    // dossier des journaux

// Ce que la fenêtre du journal et la fiche de bug savent du logiciel.
struct Logiciel {
    QString nom;              // « Pixane Video »
    QString version;
    QString depot;            // « pixane-suite/video » (page « New issue » de GitHub)
    QStringList fichiers;     // débuts des noms de journaux de ce logiciel (« Pixane Video », « pixane-export »…)
    // tableau « Environnement » en plus de la version et du système (jamais rien qui désigne une personne)
    std::function<QList<QPair<QString, QString>>()> environnement;
    // réglages enregistrés : seulement cases, choix et nombres (« nom = valeur »)
    std::function<QStringList()> reglages;
};

// Aide > Journal de fonctionnement… : la fenêtre (une seule à la fois).
void ouvrirFenetre(QWidget *parent, const Logiciel &logiciel);

// Réglages du registre (HKCU\Software\Pixane\<nom>) : cases, choix courts et nombres, jamais un texte libre, un chemin,
// une taille de fenêtre ni une liste (pour une liste, seulement son nombre d'éléments).
QStringList reglagesSimples();

} // namespace jb
