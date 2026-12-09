// Journal de bord, partie Qt (fenêtres) : messages de Qt, chien de garde « fenêtre figée », actions des menus.
#pragma once

class QWidget;

namespace jb {

void installerQt();                      // qWarning / qCritical (et les erreurs de Qt) dans le journal
// Fil qui surveille la fenêtre : si elle ne répond plus depuis « secondes », écrit où en est chaque fil (une fois par
// blocage), puis la durée du blocage quand elle répond de nouveau. À appeler depuis le fil principal.
void chienDeGarde(int secondes = 10);
void suivreActions(QWidget *fenetre);    // chaque action (menu, raccourci, bouton d'outil) notée
void ouvrirDossier();                    // Aide > Ouvrir le dossier des journaux

} // namespace jb
