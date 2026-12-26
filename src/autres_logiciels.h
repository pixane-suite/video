// Fichiers d'autres logiciels que Pixane Video n'importe pas comme médias (.prproj, .aep, .xcf…) : dire pourquoi et quoi
// faire à la place (chrypox, 26/12/2026). Même liste que le guide, « Fichiers d'autres logiciels ».
#pragma once

#include <QStringList>

class QWidget;

namespace autres_logiciels {
QString conseil(const QString &chemin); // vide : sorte de fichier inconnue ici, à essayer normalement
// Montre un seul message (sans bloquer) pour les fichiers connus ici, et renvoie les autres.
QStringList trier(QWidget *parent, const QStringList &chemins);
}
