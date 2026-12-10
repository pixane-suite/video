// Capture de l'écran et de la webcam (Montage > Capturer l'écran ou la webcam…) : choix des sources, petite barre
// « Arrêter » toujours devant (invisible dans la capture), enregistrement par pixane-capture.exe (un processus par
// source). Les fichiers sont ensuite posés sur la ligne de temps par la fenêtre principale.
#pragma once

#include <QDialog>
#include <QElapsedTimer>
#include <QRect>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QProcess;
class QTimer;

namespace capture {

struct Appareils {
    QVector<QRect> ecrans; // pixels réels ; le principal d'abord
    QStringList cameras, micros;
    QString erreur;
};
Appareils lister(); // par pixane-capture lister (quelques secondes au plus)

struct Choix {
    QRect ecran;  // vide : pas d'écran
    int ips = 30;
    bool souris = true;
    QString camera, micro; // vides : aucun
    bool decompte = true;
    bool cacher = true; // réduire Pixane Video pendant la capture de l'écran
    bool zoomSouris = true; // zoom qui suit la souris aux clics (voir zoom_souris.h)
};

} // namespace capture

class DialogueCapture : public QDialog
{
    Q_OBJECT
public:
    DialogueCapture(const capture::Appareils &a, QWidget *parent = nullptr);
    capture::Choix choix() const;

private:
    capture::Appareils m_appareils;
    QComboBox *m_ecran, *m_ips, *m_camera, *m_micro;
    QCheckBox *m_souris, *m_zoom, *m_decompte, *m_cacher;
};

// Petite barre toujours devant pendant l'enregistrement : temps écoulé et « Arrêter ». Elle n'apparaît pas dans la
// capture de l'écran (Windows 10 version 2004 ou plus récent).
class BarreCapture : public QWidget
{
    Q_OBJECT
public:
    // dossier : où ranger les fichiers ; les processus démarrent après le décompte
    BarreCapture(const capture::Choix &c, const QString &dossier, QWidget *parent = nullptr);
    ~BarreCapture() override;
    void demarrer();

signals:
    // fichiers : écran (ou vide), webcam (ou vide) ; erreur : vide si tout va bien
    void fini(const QString &ecran, const QString &webcam, const QString &erreur);

private:
    void lancer();
    void arreter();
    void termine();
    capture::Choix m_choix;
    QString m_dossier, m_fichierEcran, m_fichierCamera, m_erreur;
    QVector<QProcess *> m_processus;
    QLabel *m_temps;
    QTimer *m_horloge;
    QElapsedTimer m_depuis;
    int m_decompte = 0;
    bool m_arret = false;
};
