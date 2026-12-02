#include "signature_maj.h"

#include "cle_maj.h" // fabriqué par CMake depuis ressources/cle-publique-maj.pem

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#endif

namespace signature {

QByteArray clePublique()
{
    return QByteArray(PIXANE_CLE_MAJ).trimmed();
}

bool verifier(const QByteArray &donnees, const QByteArray &signatureBase64, const QByteArray &clePem)
{
#ifdef _WIN32
    // PEM -> DER (SubjectPublicKeyInfo)
    QByteArray corps;
    for (const QByteArray &ligne : clePem.split('\n')) {
        const QByteArray l = ligne.trimmed();
        if (!l.isEmpty() && !l.startsWith("-----"))
            corps += l;
    }
    const QByteArray der = QByteArray::fromBase64(corps);
    const QByteArray sig = QByteArray::fromBase64(signatureBase64.trimmed());
    if (der.isEmpty() || sig.size() != 64)
        return false;
    CERT_PUBLIC_KEY_INFO *info = nullptr;
    DWORD taille = 0;
    if (!CryptDecodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, reinterpret_cast<const BYTE *>(der.constData()),
                             DWORD(der.size()), CRYPT_DECODE_ALLOC_FLAG, nullptr, &info, &taille))
        return false;
    BCRYPT_KEY_HANDLE cle = nullptr;
    const bool importee = CryptImportPublicKeyInfoEx2(X509_ASN_ENCODING, info, 0, nullptr, &cle);
    LocalFree(info);
    if (!importee)
        return false;
    // seulement une clé ECDSA P-256
    wchar_t algo[64] = {};
    ULONG lu = 0;
    bool ok = BCryptGetProperty(cle, BCRYPT_ALGORITHM_NAME, reinterpret_cast<PUCHAR>(algo), sizeof algo, &lu, 0) == 0
              && QString::fromWCharArray(algo) == QLatin1String("ECDSA_P256");
    if (ok) {
        QByteArray empreinte = QCryptographicHash::hash(donnees, QCryptographicHash::Sha256);
        QByteArray s = sig;
        ok = BCryptVerifySignature(cle, nullptr, reinterpret_cast<PUCHAR>(empreinte.data()), ULONG(empreinte.size()),
                                   reinterpret_cast<PUCHAR>(s.data()), ULONG(s.size()), 0)
             == 0;
    }
    BCryptDestroyKey(cle);
    return ok;
#else
    Q_UNUSED(donnees) Q_UNUSED(signatureBase64) Q_UNUSED(clePem)
    return false;
#endif
}

bool fichierDuManifeste(const QByteArray &manifeste, const QString &produit, const QString &version, const QString &nom,
                        QString *empreinte, qint64 *taille)
{
    const QJsonObject o = QJsonDocument::fromJson(manifeste).object();
    if (o.value("produit").toString() != produit || o.value("version").toString() != version)
        return false;
    for (const QJsonValue &x : o.value("fichiers").toArray()) {
        const QJsonObject f = x.toObject();
        const QString e = f.value("sha256").toString().toLower();
        const qint64 t = qint64(f.value("taille").toDouble());
        if (f.value("nom").toString() == nom && e.size() == 64 && t > 0) {
            if (empreinte)
                *empreinte = e;
            if (taille)
                *taille = t;
            return true;
        }
    }
    return false;
}

} // namespace signature
