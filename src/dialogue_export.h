// Fenêtre « Exporter » : préréglage, taille de l'image, nom et dossier du fichier.
#pragma once

#include <QDialog>
#include <QSize>

class QComboBox;
class QLabel;
class QLineEdit;

class DialogueExport : public QDialog
{
    Q_OBJECT
public:
    DialogueExport(QSize tailleMontage, double rapport, QWidget *parent = nullptr);

    QString fichier() const;      // chemin complet du fichier à produire
    QString cle() const;          // préréglage choisi
    QSize taille() const;         // taille de l'image exportée
    bool tailleDuMontage() const; // taille inchangée

    void accept() override;

private:
    void majPrereglage();
    void majResume();

    QSize m_tailleMontage;
    double m_rapport;
    QComboBox *m_prereglage;
    QLabel *m_description;
    QComboBox *m_taille;
    QLineEdit *m_nom;
    QLineEdit *m_dossier;
    QLabel *m_resume;
};
