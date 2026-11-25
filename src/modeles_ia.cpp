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
    QDir().mkpath(modelesia::dossier());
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
        m_empreinte->addData(m_reponse->readAll());
        if (QString::fromLatin1(m_empreinte->result().toHex()) != m_modele.empreinte) {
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

