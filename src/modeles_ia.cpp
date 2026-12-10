#include "modeles_ia.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>

#include <algorithm>

#ifndef PIXANE_VERSION
#define PIXANE_VERSION "essai"
#endif

namespace {
QString tr(const char *texte)
{
    return QCoreApplication::translate("modelesia", texte);
}
} // namespace

namespace modelesia {

QString dossier()
{
    // dossier commun de la Suite Pixane (comme le moteur IA de Pixane Photo)
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/modeles");
}

QString chemin(const Modele &m)
{
    return dossier() + QLatin1Char('/') + m.fichier;
}

bool installe(const Modele &m)
{
    return QFileInfo(chemin(m)).size() == m.taille;
}

Modele whisper()
{
    return {QStringLiteral("ggml-large-v3-turbo-q5_0.bin"),
            QStringLiteral("https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin"),
            574041195, QStringLiteral("394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2")};
}

Modele modnet()
{
    return {QStringLiteral("modnet.onnx"), QStringLiteral("https://huggingface.co/Xenova/modnet/resolve/main/onnx/model.onnx"),
            25888640, QStringLiteral("07c308cf0fc7e6e8b2065a12ed7fc07e1de8febb7dc7839d7b7f15dd66584df9")};
}

Modele demucs()
{
    return {QStringLiteral("htdemucs.onnx"), QStringLiteral("https://huggingface.co/StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx"), 165612636,
            QStringLiteral("d05c269d0178d2a72ad484b10b11dd370193fc923201c3b27a99f848745db70a")};
}

Modele reperageTexte()
{
    return {QStringLiteral("pp-ocrv4-det.onnx"),
            QStringLiteral("https://huggingface.co/SWHL/RapidOCR/resolve/main/PP-OCRv4/ch_PP-OCRv4_det_infer.onnx"), 4745517,
            QStringLiteral("d2a7720d45a54257208b1e13e36a8479894cb74155a5efe29462512d42f49da9")};
}

Modele lama()
{
    // version de Carve/LaMa-ONNX (taille fixe, transformées de Fourier en calculs à 4 dimensions) : lisible par DirectML ;
    // déposée avec les versions de Pixane Video
    return {QStringLiteral("lama-pixane.onnx"),
            QStringLiteral("https://github.com/pixane-suite/video/releases/download/modeles-ia/lama-pixane.onnx"), 208153167,
            QStringLiteral("7a89f9a4dccccc56ea7facb06416a4b51609f853cc4f5e1d8ffa14649e545098")};
}

// versions ONNX faites par Pixane (D:\dev-pixane\agrandir), déposées avec les versions de Pixane Video
Modele agrandissement()
{
    return {QStringLiteral("agrandir-x4.onnx"),
            QStringLiteral("https://github.com/pixane-suite/video/releases/download/modeles-ia/agrandir-x4.onnx"), 4866398,
            QStringLiteral("0e25cccd9fd28db36acc35260532bf690d5617d8f0cafc59ac7c644578ba7306")};
}

Modele ralenti()
{
    return {QStringLiteral("ralenti-rife.onnx"),
            QStringLiteral("https://github.com/pixane-suite/video/releases/download/modeles-ia/ralenti-rife.onnx"), 22787763,
            QStringLiteral("786edec21e4c9eed12fa1a32b751a7ade072773fe35f0938c84a685be811767e")};
}

QVector<Modele> suivi()
{
    const QString u = QStringLiteral("https://huggingface.co/jax-image-tools/sam21-tiny-video-onnx/resolve/3cb090d9d0b4c897281fdcac7765c0f3a888c49f/");
    return {{QStringLiteral("suivi-vision.onnx"), u + QStringLiteral("vision_encoder.onnx"), 109497134,
             QStringLiteral("98311f41182f40c57cac2522180fff34b53931ce981412ddd8643ec27fb830e3")},
            {QStringLiteral("suivi-attention.onnx"), u + QStringLiteral("memory_attention.onnx"), 32364264,
             QStringLiteral("afd5045a8fe48628d4da49a82b77351a43f7554f1f101a5052ab74aae69e3737")},
            {QStringLiteral("suivi-decodeur.onnx"), u + QStringLiteral("mask_decoder.onnx"), 17800545,
             QStringLiteral("6e75023b52586314ab1dcf5a49fb9731a983ffe2b7b2a419bd42cd2b2e77effa")},
            {QStringLiteral("suivi-memoire.onnx"), u + QStringLiteral("memory_encoder.onnx"), 5586836,
             QStringLiteral("3a97e8ba25180b39e938ab52a0c4d085007b25f3e919f5672d4ecbcdd2ab9ee3")}};
}

bool installes(const QVector<Modele> &m)
{
    return std::all_of(m.begin(), m.end(), installe);
}

qint64 taille(const QVector<Modele> &m)
{
    qint64 t = 0;
    for (const Modele &x : m)
        t += x.taille;
    return t;
}

} // namespace modelesia

// ---------------------------------------------------------------------------------------------------------------

TelechargementModele::TelechargementModele(const modelesia::Modele &modele, QObject *parent)
    : QObject(parent)
    , m_modele(modele)
{
}

TelechargementModele::~TelechargementModele()
{
    annuler();
}

void TelechargementModele::demarrer()
{
    if (m_reponse)
        return;
    QDir().mkpath(QFileInfo(modelesia::chemin(m_modele)).absolutePath()); // sous-dossier (traductionr-en…)
    m_fichier = new QFile(modelesia::chemin(m_modele) + QStringLiteral(".part"), this);
    if (!m_fichier->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        finir(false, tr("Impossible d'écrire dans %1.")
                         .arg(QDir::toNativeSeparators(modelesia::dossier())));
        return;
    }
    m_empreinte = new QCryptographicHash(QCryptographicHash::Sha256);
    if (!m_reseau)
        m_reseau = new QNetworkAccessManager(this);
    QNetworkRequest demande{QUrl(m_modele.url)};
    demande.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    demande.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("PixaneVideo/" PIXANE_VERSION));
    m_reponse = m_reseau->get(demande);
    connect(m_reponse, &QNetworkReply::readyRead, this, [this] {
        const QByteArray morceau = m_reponse->readAll();
        m_empreinte->addData(morceau);
        if (m_fichier->write(morceau) != morceau.size()) {
            finir(false, tr("Disque plein ?"));
        }
    });
    connect(m_reponse, &QNetworkReply::downloadProgress, this, [this](qint64 recu, qint64 total) {
        emit progression(recu, total > 0 ? total : m_modele.taille);
    });
    connect(m_reponse, &QNetworkReply::finished, this, [this] {
        if (!m_reponse)
            return;
        if (m_reponse->error() != QNetworkReply::NoError) {
            finir(false, m_reponse->errorString());
            return;
        }
        const QByteArray reste = m_reponse->readAll();
        m_empreinte->addData(reste);
        m_fichier->write(reste);
        m_fichier->flush();
        // sans empreinte (petit fichier d'une version fixée) : la taille est vérifiée
        if (m_modele.empreinte.isEmpty() ? m_fichier->size() != m_modele.taille
                                         : QString::fromLatin1(m_empreinte->result().toHex()) != m_modele.empreinte) {
            finir(false, tr("Le fichier reçu est abîmé (empreinte différente)."));
            return;
        }
        finir(true, QString());
    });
}

void TelechargementModele::annuler()
{
    if (m_reponse)
        finir(false, QString());
}

void TelechargementModele::finir(bool reussi, const QString &erreur)
{
    if (m_reponse) {
        m_reponse->disconnect(this);
        m_reponse->abort();
        m_reponse->deleteLater();
        m_reponse = nullptr;
    }
    QString message = erreur;
    if (m_fichier) {
        const QString part = m_fichier->fileName();
        m_fichier->close();
        delete m_fichier;
        m_fichier = nullptr;
        if (reussi) {
            QFile::remove(modelesia::chemin(m_modele));
            if (!QFile::rename(part, modelesia::chemin(m_modele))) {
                reussi = false;
                message = tr("Impossible d'écrire dans %1.")
                              .arg(QDir::toNativeSeparators(modelesia::dossier()));
            }
        }
        if (!reussi)
            QFile::remove(part);
    }
    delete m_empreinte;
    m_empreinte = nullptr;
    emit fini(reussi, message);
}

