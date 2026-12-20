// « Ajouter une police… » : installe des polices TrueType / OpenType (.ttf, .otf, .ttc, ou un .zip qui en contient) pour
// le compte Windows, sans droits d'administrateur : %LOCALAPPDATA%\Microsoft\Windows\Fonts + registre, comme le fait
// Windows. Elles servent donc dans toute la Suite et dans les autres logiciels ; on les retire dans les Paramètres de
// Windows. Même fichier dans Pixane Video et Pixane Motion (Pixane Photo : installation_polices.py).
#pragma once

#include <QString>
#include <QStringList>

class QWidget;

namespace installpolices {

struct Bilan {
    QStringList familles; // polices prêtes (nouvelles ou déjà là)
    int nouvelles = 0;    // fichiers installés
    int deja = 0;         // fichiers déjà installés
    int refuses = 0;      // pas une police, ou copie impossible
};

// « essai » : dossier à la place de celui de Windows, sans rien inscrire (essais).
Bilan installer(const QStringList &fichiers, const QString &essai = {});

// Choix des fichiers, installation, puis le bilan à montrer (vide : annulé).
QString demander(QWidget *parent, QStringList *familles = nullptr);

} // namespace installpolices
