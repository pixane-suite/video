// Multicaméra : choix des prises (Montage > Multicaméra…) et panneau des caméras (images de chaque caméra à la tête
// de lecture ; un clic, ou les touches 1 à 9, montre cette caméra à partir de là).
#pragma once

#include <QDialog>
#include <QStringList>
#include <QVector>

class Moteur;
class QComboBox;
class QListWidget;
class QToolButton;
class QTimer;
class QGridLayout;
class QLabel;

class DialogueMulticam : public QDialog
{
    Q_OBJECT
public:
    DialogueMulticam(const QStringList &videos, QWidget *parent = nullptr);
    QStringList fichiers() const;  // cochés, dans l'ordre (caméra 1, 2…)
    int son() const;               // rang (dans fichiers()) de la caméra dont on garde le son

private:
    void majSon();
    QListWidget *m_liste;
    QComboBox *m_son;
    class QPushButton *m_ok = nullptr;
};

class PanneauAngles : public QWidget
{
    Q_OBJECT
public:
    explicit PanneauAngles(Moteur *moteur, QWidget *parent = nullptr);
    void basculer(int angle); // caméra « angle » à la tête de lecture

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void construire();
    void majImages();
    Moteur *m_moteur;
    QGridLayout *m_grille;
    QLabel *m_aide;
    QVector<QToolButton *> m_boutons;
    QTimer *m_minuterie;
    int m_dernierePosition = -1, m_dernierAngle = -1;
};
