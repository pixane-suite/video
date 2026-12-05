// Taille d'une vidéo ou d'une image dans le montage, quand elle n'a pas la taille du montage : ajustée (toute l'image,
// bandes si besoin), remplie (bords coupés) ou taille d'origine (un pixel = un pixel). La question est posée quand on
// pose le clip sur la ligne de temps ; réponse gardée dans les réglages si « Ne plus demander ».
#pragma once

#include <QDialog>
#include <QString>
#include <QVector>

class Moteur;
class QButtonGroup;
class QCheckBox;

namespace cadrage {

struct Choix {
    QString cle; // « » = ajuster, « remplir », « origine »
    QString nom;
    QString explication;
};
QVector<Choix> choix();

// Réglage : « demander » (au départ), « ajuster », « remplir » ou « origine ».
QString reglage();
void setReglage(const QString &r);

// Le cadrage à donner à ce fichier : celui des réglages, ou demandé. false : annulé, ne pas poser le clip.
// « deja » : réponse donnée pour les fichiers posés ensemble (nulle la première fois).
bool pour(Moteur &m, const QString &chemin, QWidget *parent, QString &cle, QString *deja = nullptr);

} // namespace cadrage

class DialogueCadrage : public QDialog
{
    Q_OBJECT
public:
    // nombre > 0 : question posée après un changement de taille du montage, pour « nombre » clips déjà posés
    DialogueCadrage(Moteur &m, const QString &chemin, QWidget *parent = nullptr, int nombre = 0);
    QString cle() const;
    bool nePlusDemander() const;

private:
    QButtonGroup *m_groupe;
    QCheckBox *m_plus;
    QVector<QString> m_cles;
};
