// Égaliseur et compresseur d'une piste audio (clic droit sur la piste) : 5 curseurs, réglages tout faits,
// compresseur. Les changements s'entendent tout de suite ; Annuler remet les réglages d'avant.
#pragma once

#include "moteur.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QSlider;

class DialogueSonPiste : public QDialog
{
    Q_OBJECT
public:
    DialogueSonPiste(Moteur *moteur, int piste, QWidget *parent = nullptr);

    struct Prereglage {
        QString nom;
        double bandes[5];
    };
    static QVector<Prereglage> prereglages();

protected:
    void reject() override;

private:
    void montrer(const SonPiste &s);
    void envoyer();
    Moteur *m_moteur;
    int m_piste;
    SonPiste m_avant;
    QSlider *m_curseurs[5];
    QLabel *m_valeurs[5];
    QComboBox *m_prereglage, *m_compresseur;
    bool m_maj = false;
};
