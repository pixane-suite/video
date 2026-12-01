// Un seul Pixane Video ouvert : un 2e ne s'ouvre jamais, même si le premier ne répond pas (verrou de Windows, rendu tout
// seul à la fin du programme, aussi après un plantage). Il donne ses fichiers au premier, qui passe devant, puis se ferme.
// Les essais (PIXANE_REGLAGES) ne sont pas concernés.
#pragma once

#include <QObject>
#include <QStringList>

class QLocalServer;

class InstanceUnique : public QObject
{
    Q_OBJECT
public:
    explicit InstanceUnique(QObject *parent = nullptr);

    // Faux : un autre est déjà ouvert. « attente » : le temps laissé à l'ancien pour se fermer (ms).
    bool prendre(int attente = 0);
    // Donne les fichiers à celui qui est ouvert ; faux s'il ne répond pas.
    bool transmettre(const QStringList &fichiers);

signals:
    void demande(const QStringList &fichiers);

private:
    void ecouter();

    QString m_nom;
    QLocalServer *m_serveur = nullptr;
};
