// Fichier > Ajouter un 5.1 à des vidéos finies… : une piste 5.1 créée à partir de la stéréo, dans une copie de chaque vidéo.
// L'image et le son d'origine sont recopiés sans être réencodés, puis vérifiés (pixane-export, voir surround.h). Les
// originaux ne sont jamais modifiés. Fenêtre à part : on peut continuer à monter pendant le calcul.
#pragma once

#include <QDialog>
#include <QStringList>
#include <QVector>

#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QProcess;
class QProgressBar;
class QPushButton;
class QSlider;
class QTreeWidget;

class DialogueAjout51 : public QDialog
{
    Q_OBJECT
public:
    explicit DialogueAjout51(QWidget *parent = nullptr);
    ~DialogueAjout51() override;
    // demande le modèle de séparation s'il n'est pas là ; faux : refusé
    std::function<bool()> modeleVoix;
    int ajouter(const QStringList &chemins); // fichiers ou dossiers ; renvoie le nombre de vidéos ajoutées
    void demarrer();
    bool calcule() const { return m_processus; }
    bool quitterPossible(); // demande s'il faut arrêter le calcul ; faux : on continue
    QStringList etats() const; // (essais)
    void reglerPour(const QString &methode, const QString &dossier); // (essais)

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void reject() override;

private:
    enum class Etat { Attente, EnCours, Fini, Saute, Echec };
    struct Ligne {
        QString source, cible;
        Etat etat = Etat::Attente;
        QString detail;
    };
    void suivante();
    void lire();
    void termine(int code);
    void arreter();
    void nettoyer(const QString &cible);
    void montrer(int i);
    void majBoutons();
    void majNote();
    QString cible(const QString &source) const;

    QVector<Ligne> m_lignes;
    int m_courante = -1;
    bool m_arret = false;
    QProcess *m_processus = nullptr;
    QString m_journal;

    QTreeWidget *m_liste;
    QComboBox *m_methode, *m_piste;
    QSlider *m_arriere;
    QLineEdit *m_dossier;
    QLabel *m_note, *m_etat;
    QProgressBar *m_barre;
    QPushButton *m_ajouter, *m_ajouterDossier, *m_retirer, *m_parcourir, *m_demarrer, *m_ouvrir;
};
