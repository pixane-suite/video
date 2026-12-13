// Réglages d'un titre fait dans Pixane Motion (.pixmot) : la même fenêtre que le bandeau artiste et titre. Les textes
// d'abord, puis les options (logo, couleurs, police, nombres, durée), gardées pour la prochaine fois ; l'aperçu animé est
// calculé par Pixane Motion, en petit, dans un programme à part.
#pragma once

#include "projets_motion.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QVector>

class QDoubleSpinBox;
class QLabel;

class DialogueTitreMotion : public QDialog
{
    Q_OBJECT
public:
    // « ajout » : bouton « Ajouter » ; sinon « Appliquer » et « Valeurs d'origine »
    DialogueTitreMotion(const QString &pixmot, const projets_motion::Choix &choix, bool ajout, QWidget *parent = nullptr);
    ~DialogueTitreMotion() override;

    projets_motion::Choix choix() const; // seulement ce qui diffère du modèle
    void accept() override;
    void done(int resultat) override;   // fenêtre fermée : l'aperçu s'arrête

private:
    void construire(const projets_motion::Choix &choix, bool ajout);
    void regler(const QString &nom, const QJsonValue &v);
    void demander();                  // aperçu à refaire (après une courte attente)
    void calculer(bool animation);    // l'image du milieu, puis l'animation entière
    void jouer();
    void dessiner(const QImage &image);
    bool eventFilter(QObject *o, QEvent *e) override;

    QString m_pixmot;
    projets_motion::Reglables m_reglables;
    QJsonObject m_valeurs;            // valeur de chaque réglage, par nom
    QLabel *m_apercu;
    QDoubleSpinBox *m_duree = nullptr;
    QTemporaryDir m_dossier;
    QProcess *m_calcul = nullptr;
    int m_numero = 0;                 // dernier calcul demandé : les précédents sont abandonnés
    QTimer m_attente, m_lecture;
    QElapsedTimer m_depuis;
    QVector<QImage> m_images;
    QImage m_fixe;
    QRectF m_zone;                    // partie de l'image montrée (0 à 1)
};
