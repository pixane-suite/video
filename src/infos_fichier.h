// Informations détaillées sur un fichier vidéo, image ou son (lues par FFmpeg) : général, chaque piste vidéo, son,
// sous-titres, chapitres. Montrées par DialogueInfosFichier (clic droit > Informations sur le fichier…).
#pragma once

#include <QPair>
#include <QString>
#include <QVector>

namespace infosfichier {

struct Partie {
    QString titre;
    QVector<QPair<QString, QString>> lignes; // nom, valeur
};

QVector<Partie> lire(const QString &chemin, QString *erreur = nullptr);
QString enTexte(const QVector<Partie> &parties); // pour copier ou enregistrer

} // namespace infosfichier
