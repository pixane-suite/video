// Artiste, titre et année écrits dans un fichier vidéo ou son (étiquettes du conteneur, lues par VLC, l'Explorateur…) :
// à l'exportation (fenêtre Exporter) et sur un fichier déjà fait (copie sans réencodage, l'original n'est pas touché).
#pragma once

#include <QDialog>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <functional>

class QLineEdit;

namespace etiquettes {

struct Infos {
    QString artiste, titre, annee;
    bool vide() const { return artiste.isEmpty() && titre.isEmpty() && annee.isEmpty(); }
    QJsonObject json() const;
    static Infos depuis(const QJsonObject &o);
};

Infos lire(const QString &fichier);                 // ce que le fichier contient
// Pour remplir les cases : ce que le fichier contient, complété par son nom (« Artiste - Titre (année) … »)
Infos proposer(const QString &fichier);
QStringList proprietes(const Infos &i);             // pour pixane-export ; une case vide n'est pas écrite
bool formatPossible(const QString &format); // format d'exportation qui garde ces informations
bool possible(const QString &fichier);              // format qui sait garder ces étiquettes
// Copie « source » dans « sortie » (même format) avec ces étiquettes ; image, sons, sous-titres et chapitres recopiés
// tels quels. avance(0..1) renvoie false pour arrêter. Une case vide retire l'étiquette.
bool copier(const QString &source, const QString &sortie, const Infos &i, QString &erreur,
            const std::function<bool(double)> &avance = {});

} // namespace etiquettes

// « Artiste, titre et année… » d'un fichier déjà fait
class DialogueEtiquettes : public QDialog
{
    Q_OBJECT
public:
    explicit DialogueEtiquettes(const QString &fichier, QWidget *parent = nullptr);
    void accept() override;

private:
    QString m_fichier;
    QLineEdit *m_artiste, *m_titre, *m_annee;
};
