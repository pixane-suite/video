// Moteur IA de la Suite Pixane (ComfyUI, installé avec Pixane Photo) : Pixane Video s'en sert pour redessiner à pleine
// définition ce que LaMa invente quand on enlève un élément (Flux Fill, voir ia_affinage.h).
//
// Un moteur déjà ouvert est réutilisé (ComfyUI Desktop : port 8188 ; celui de Pixane Photo : 8189) ; sinon Pixane Video
// démarre le sien, caché (port 8190), et l'arrête en se fermant. Rien n'est installé ni téléchargé ici : sans ComfyUI ou
// sans le modèle Flux Fill, l'effacement garde LaMa seul.
#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>

#include <functional>

namespace moteuria {

// réglage « ia/affiner_flux » (Préférences > Intelligence artificielle), vrai par défaut
bool affinageVoulu();
void setAffinageVoulu(bool oui);

// dossier de ComfyUI (celui de main.py), vide s'il n'est pas installé (recherche sur le disque seulement)
QString dossierComfyUi();

// affinage voulu et ComfyUI installé : sert aussi à la clé des résultats (un autre calcul)
bool affinagePossible();

class Moteur : public QObject
{
    Q_OBJECT
public:
    static Moteur &instance();
    ~Moteur() override;

    // Prépare le moteur (le démarre au besoin, jusqu'à 4 min) puis appelle suite avec le texte à passer à pixane-ia
    // (« affiner=… »), vide si l'affinage n'est pas possible. Toujours appelé, plus tard, dans le fil principal.
    void preparer(QObject *contexte, const std::function<void(const QString &argument)> &suite);
    // arrête le moteur démarré par Pixane Video (pas celui d'un autre logiciel)
    void arreter();

signals:
    void etat(const QString &texte); // « démarrage du moteur IA… », vide quand c'est fini

private:
    Moteur() = default;
    QString chercher(int port); // « port|modèle|complet ou gguf » si ce port répond et a Flux Fill, sinon vide

    QPointer<QProcess> m_processus;
    QString m_argument;
    bool m_sansModele = false;
};

} // namespace moteuria
