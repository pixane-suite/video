// Modèles d'intelligence artificielle : téléchargés à la demande (une seule fois) dans le dossier commun de la Suite
// Pixane, %LOCALAPPDATA%\Pixane\modeles, avec leur empreinte SHA-256 vérifiée.
//   - Whisper large-v3-turbo (OpenAI, MIT) : sous-titres automatiques ;
//   - MODNet (ZHKKKe, Apache-2.0) : détourage des personnes ;
//   - HT-Demucs (Meta, MIT ; version ONNX de StemSplitio, MIT) : séparation de la voix et de la musique ;
//   - PP-OCRv4 det (PaddleOCR, Apache-2.0 ; version ONNX de RapidOCR, Apache-2.0) : repérage du texte ;
//   - LaMa (Samsung AI, Apache-2.0 ; version ONNX de Carve, Apache-2.0, adaptée par Pixane pour DirectML) : enlever
//     un texte (remplir ce qui n'est visible dans aucune image) ;
//   - SAM 2.1 « tiny » (Meta, Apache-2.0 ; version ONNX de jax-image-tools, Apache-2.0) : suivre un élément qui bouge ;
//   - Real-ESRGAN « general x4v3 » (Xintao Wang, BSD-3 ; version ONNX faite par Pixane) : agrandir une vidéo ;
//   - RIFE 4.25 (hzwer, MIT ; version ONNX faite par Pixane) : ralenti fluide (images inventées entre les vraies).
#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class QCryptographicHash;
class QFile;
class QNetworkAccessManager;
class QNetworkReply;

namespace modelesia {

struct Modele {
    QString fichier;   // nom du fichier dans le dossier des modèles
    QString url;
    qint64 taille = 0; // octets
    QString empreinte; // SHA-256
};

QString dossier();
QString chemin(const Modele &m);
bool installe(const Modele &m);

Modele whisper();
Modele modnet();
Modele demucs();
Modele reperageTexte();
Modele lama();
QVector<Modele> suivi(); // SAM 2.1 : les quatre fichiers
Modele agrandissement();
Modele ralenti();
bool installes(const QVector<Modele> &m);
qint64 taille(const QVector<Modele> &m);

} // namespace modelesia

// Téléchargement d'un modèle (fichier .part effacé si on annule ou si l'empreinte est fausse).
class TelechargementModele : public QObject
{
    Q_OBJECT
public:
    explicit TelechargementModele(const modelesia::Modele &modele, QObject *parent = nullptr);
    ~TelechargementModele() override;
    void demarrer();
    void annuler();
    bool enCours() const { return m_reponse != nullptr; }
    const modelesia::Modele &modele() const { return m_modele; }

signals:
    void progression(qint64 recu, qint64 total);
    void fini(bool reussi, const QString &erreur);

private:
    void finir(bool reussi, const QString &erreur);

    modelesia::Modele m_modele;
    QNetworkAccessManager *m_reseau = nullptr;
    QNetworkReply *m_reponse = nullptr;
    QFile *m_fichier = nullptr;
    QCryptographicHash *m_empreinte = nullptr;
};
