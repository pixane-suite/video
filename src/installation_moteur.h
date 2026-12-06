// Installation du moteur IA de la Suite Pixane par Pixane Video, quand Pixane Photo ne l'a pas déjà mis : ComfyUI portable,
// l'extension GGUF et Flux Fill avec ses encodeurs. Même dossier (%LOCALAPPDATA%\Pixane\moteur par défaut), mêmes fichiers
// et même fiche « pixane.json » que l'installation de Pixane Photo (pixane/installation_moteur.py) : Photo le reconnaît et
// n'ajoute ensuite que ses propres modèles. Tout vient des sites officiels (GitHub, Hugging Face), avec reprise et
// empreinte SHA-256 vérifiée. ComfyUI (GPL-3.0) est un programme à part, lancé dans son propre processus.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVector>

#include <atomic>

class QThread;

namespace installmoteur {

struct Element {
    QString cle, nom, url;
    qint64 taille = 0; // octets (0 : archive GitHub, petite, taille inconnue d'avance)
    QString sha256, licence;
    QString genre;     // « outil », « 7z », « zip », « modele »
    QString dest;      // dans ComfyUI_windows_portable (dossier pour « zip », fichier pour « modele »)
    QString fichier() const { return url.section(QLatin1Char('/'), -1); }
};

// version du pilote NVIDIA (ex. 610.88), 0 sans carte NVIDIA
double versionPilote();
// ce que Pixane Video installe (pilote récent : ComfyUI pour CUDA 13, sinon CUDA 12.6)
QVector<Element> catalogue(bool piloteRecent);
bool elementVideo(const Element &e); // modèles de l'IA vidéo (finition de l'effacement) : facultatifs
QString dossierDefaut();       // %LOCALAPPDATA%\Pixane\moteur
QString dossierChoisi();       // celui déjà choisi (par Photo ou Video), sinon le dossier par défaut
QString racine(const QString &dossier); // <dossier>\ComfyUI_windows_portable
bool present(const QString &dossier, const Element &e);
qint64 tailleRestante(const QString &dossier, const QVector<Element> &elements); // place disque encore nécessaire
QString journal();             // %LOCALAPPDATA%\Pixane\installation_moteur.log (le même que Photo)
QString licenceFlux();         // adresse de la licence FLUX.1 [dev]
QString dossierComplement();   // %LOCALAPPDATA%\Pixane\complement : téléchargements en cours pour un moteur existant

// Moteur déjà installé (par Photo, ComfyUI Desktop…) : ce qui manque à Pixane Video, avec le chemin complet où ce moteur
// range ses fichiers. objectInfo : réponse de /object_info ; dossiersModeles : de /experiment/models ; dossierMain : celui
// de main.py. notes : à montrer (extension déjà là mais pas encore chargée…).
QVector<Element> manquants(const QByteArray &objectInfo, const QByteArray &dossiersModeles, const QString &dossierMain,
                           QStringList *notes);

// Travail dans un fil à part ; les signaux arrivent dans le fil de l'appelant.
class Installation : public QObject
{
    Q_OBJECT
public:
    // complement : moteur existant, éléments avec un chemin complet, dossier = celui des téléchargements en cours ;
    // python : celui de ce moteur (bibliothèque gguf)
    Installation(const QString &dossier, const QVector<Element> &elements, bool complement = false, const QString &python = {},
                 QObject *parent = nullptr);
    ~Installation() override;
    void lancer();
    void arreter() { m_arret = true; }
    bool enCours() const;

signals:
    void etat(const QString &cle, const QString &texte);
    void progres(double fait, double total, double vitesse);
    void fini(bool reussi, const QString &message);

private:
    void travail();
    void telecharger(const Element &e, const QString &cible);
    void telechargerUneFois(const Element &e, const QString &part);
    void lancerOutil(const QString &cle, const QString &programme, const QStringList &args, const QString &erreur);
    void ecrireInfos(const QString &r);

    QString chemin(const Element &e) const;

    QString m_dossier;
    QVector<Element> m_elements;
    bool m_complement = false;
    QString m_python;
    QThread *m_fil = nullptr;
    std::atomic<bool> m_arret{false};
    double m_total = 0, m_fait = 0, m_base = 0, m_recu = 0;
    QVariantMap m_versions;
};

} // namespace installmoteur
