// Moteur IA de la Suite Pixane (ComfyUI, installé avec Pixane Photo) : Pixane Video s'en sert pour redessiner à pleine
// définition ce que LaMa invente quand on enlève un élément (Flux Fill, voir ia_affinage.h).
//
// ComfyUI Desktop ouvert (port 8188) : réutilisé. Sinon le moteur commun de la Suite (port 8189), tenu par le gardien
// (ressources/gardien_moteur.py, le même que celui de Pixane Photo) : Video s'y inscrit, le gardien le démarre au besoin
// et ne l'arrête que lorsque plus aucun logiciel Pixane ne s'en sert (un logiciel qui se ferme ne le coupe pas aux
// autres). Rien n'est installé ni téléchargé ici : sans ComfyUI ou sans le modèle Flux Fill, l'effacement garde LaMa seul.
#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>

#include <functional>

class QNetworkAccessManager;

namespace moteuria {

// réglage « ia/affiner_flux » (Préférences > Intelligence artificielle), vrai par défaut
bool affinageVoulu();
void setAffinageVoulu(bool oui);

// dossier de ComfyUI (celui de main.py), vide s'il n'est pas installé (recherche sur le disque seulement)
QString dossierComfyUi();
QString pythonComfyUi(); // le Python de ce ComfyUI
// ComfyUI installé avec tout ce que demande Flux Fill (modèle, encodeurs T5 et CLIP-L, VAE, extension GGUF au besoin),
// vu sur le disque seulement (sans démarrer le moteur)
bool fluxFillSurDisque();

// affinage voulu et ComfyUI installé : sert aussi à la clé des résultats (un autre calcul)
bool affinagePossible();

// Finition de l'effacement par l'IA vidéo (Wan VACE, voir ia_video.inc) : réglage « ia/finition_video » (vrai par
// défaut), modèles vus sur le disque ; possible = voulue et modèles là (sert aussi à la clé des résultats).
bool finitionVoulue();
void setFinitionVoulue(bool oui);
bool finitionSurDisque();
// mode rapide (accélérateur CausVid) : « ia/finition_rapide », faux par défaut (il invente parfois des objets)
bool finitionRapide();
void setFinitionRapide(bool oui);
bool finitionPossible();

class Moteur : public QObject
{
    Q_OBJECT
public:
    static Moteur &instance();
    ~Moteur() override;

    // Prépare le moteur (le démarre au besoin, jusqu'à 4 min) puis appelle suite avec le texte à passer à pixane-ia
    // (« affiner=… »), vide si l'affinage n'est pas possible. Toujours appelé, plus tard, dans le fil principal.
    void preparer(QObject *contexte, const std::function<void(const QString &argument)> &suite);
    // Pareil pour la finition vidéo : suite(« port|vace|texte|vae|accélérateur » à passer en « video=… »), vide si
    // elle n'est pas possible (moteur absent, modèles pas vus par le moteur).
    void preparerVideo(QObject *contexte, const std::function<void(const QString &argument)> &suite);
    // Un moteur qui répond (déjà ouvert, sinon le nôtre démarré caché, avec ou sans Flux Fill) : suite(port), -1 si aucun.
    void joindre(QObject *contexte, const std::function<void(int port)> &suite);
    // arrête le moteur démarré par Pixane Video (pas celui d'un autre logiciel)
    void arreter();
    // après une installation : tout est recherché à nouveau (et le nôtre redémarré au besoin)
    void oublier();
    bool estLeNotre(int port) const;
    static QByteArray lire(int port, const QString &chemin, int delai); // réponse d'une adresse du moteur (vide : erreur)
    static bool repond(int port);

    // État pour la pastille de la barre d'état (comme dans Pixane Photo), surveillé toutes les quelques secondes sans
    // rien bloquer : « absent » (pas installé), « veille » (installé, démarre au besoin), « demarrage », « pret » (avec
    // Flux Fill), « incomplet » (ouvert, mais sans Flux Fill).
    void surveiller();
    QString etatCourant() const { return m_etat; }
    int portOuvert() const { return m_portOuvert; }

signals:
    void etat(const QString &texte); // « démarrage du moteur IA… », vide quand c'est fini
    void changement();               // etatCourant() a changé

private:
    Moteur() = default;
    void verifier();
    void poser(const QString &e);
    QString chercher(int port); // « port|modèle|complet ou gguf » si ce port répond et a Flux Fill, sinon vide
    QString chercherVideo(int port); // « port|vace|texte|vae|accélérateur » si ce port a les modèles vidéo

    QPointer<QProcess> m_processus;
    QString m_argument;
    bool m_sansModele = false;
    unsigned long m_adopte = 0, m_adopteEcoute = 0; // moteur du port 8190 resté d'une session coupée : repris, arrêté avec nous
    void adopterOrphelin();
    bool m_inscrit = false; // inscrit auprès du gardien du moteur commun
    void inscrire();
    void desinscrire();
    bool lancerGardien(const QString &dossierComfy);
    QString m_etat = QStringLiteral("veille");
    bool m_demarrage = false, m_enVerification = false;
    int m_portOuvert = -1;
    QNetworkAccessManager *m_reseau = nullptr;
};

} // namespace moteuria
