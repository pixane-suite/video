// Sous-titres > Rechercher dans ce qui est dit… (Ctrl+F) : trouver un mot ou une phrase dite dans le montage.
// Cherche dans la parole entendue (le montage est écouté une fois par pixane-ia, comme pour les sous-titres
// automatiques ; résultat gardé dans le dossier de travail tant que le montage ne change pas), sinon dans les
// sous-titres du montage. Un clic sur un résultat y amène la tête de lecture ; des marqueurs peuvent être posés.
#pragma once

#include "sous_titres.h"

#include <QDialog>

class Moteur;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;

class DialogueRecherche : public QDialog
{
    Q_OBJECT
public:
    DialogueRecherche(Moteur *moteur, QWidget *parent = nullptr);
    void preparer(); // relit la source (montage changé ?) ; appelé à chaque ouverture

protected:
    void reject() override;

private:
    void chercher();
    void ecouter();
    void majEtat();
    void marquer();

    Moteur *m_moteur;
    TelechargementModele *m_telechargement;
    Transcription *m_transcription;
    QLineEdit *m_texte;
    QLabel *m_source, *m_compte;
    QListWidget *m_resultats;
    QPushButton *m_ecouter, *m_marquer;
    QProgressBar *m_barre;
    QVector<SousTitre> m_passages;
    QVector<soustitres::Trouvaille> m_trouve;
    QString m_empreinte;
    bool m_entendu = false; // passages = parole entendue (sinon : sous-titres du montage)
};
