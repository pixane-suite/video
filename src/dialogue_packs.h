// Fichier > Packs Pixane… : packs ajoutés (LUT, Lottie, vidéos d'effets, modèles de titres), ajout d'un pack (.pixpack
// ou dossier), création d'un pack à partager, retrait. Les animations et vidéos d'un pack s'ajoutent aux MÉDIAS ; les LUT
// sont proposées par le bouton LUT de l'étalonnage ; les modèles de titres dans « Modèles de titres ».
#pragma once

#include "packs.h"

#include <QDialog>

#include <functional>

class QLabel;
class QListWidget;
class QPushButton;

class DialoguePacks : public QDialog
{
    Q_OBJECT
public:
    explicit DialoguePacks(QWidget *parent = nullptr);
    std::function<void(const QStringList &)> importer; // ajoute des fichiers aux MÉDIAS
    void ajouter(const QString &chemin);                 // ajoute un pack (aussi par glisser-déposer)

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    void remplir(const QString &choisir = QString());
    void montrer();
    void creer();
    const packs::Pack *courant() const;

    QVector<packs::Pack> m_packs;
    QListWidget *m_liste, *m_contenu;
    QLabel *m_fiche;
    QPushButton *m_importer, *m_retirer;
};
