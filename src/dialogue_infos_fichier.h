// Fenêtre « Informations sur le fichier » : tout ce que l'on sait d'une vidéo, d'une image ou d'un son (format,
// codecs, taille, images par seconde, couleurs, pistes de son, sous-titres, chapitres), à copier ou enregistrer.
#pragma once

#include <QDialog>

class QTreeWidget;

class DialogueInfosFichier : public QDialog
{
    Q_OBJECT
public:
    explicit DialogueInfosFichier(const QString &chemin, QWidget *parent = nullptr);
    QString texte() const { return m_texte; }

private:
    QTreeWidget *m_arbre;
    QString m_texte, m_chemin;
};
