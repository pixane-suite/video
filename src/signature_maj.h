// Mises à jour signées de la Suite Pixane : chaque version publiée contient « pixane-maj.json » (produit, version,
// nom, taille et empreinte SHA-256 de l'installateur) et « pixane-maj.json.sig », sa signature (ECDSA P-256 et
// SHA-256) faite par l'auteur avec sa clé privée (outils/signature_pixane.py, signer-version.cmd). Le logiciel la
// vérifie avec la clé publique de la Suite qu'il contient : un installateur non signé par l'auteur n'est pas installé.
// Vérification par la cryptographie de Windows (CNG), sans bibliothèque en plus.
#pragma once

#include <QByteArray>
#include <QString>

namespace signature {

// Clé publique de la Suite intégrée au programme (ressources/cle-publique-maj.pem) ; vide si le programme a été
// compilé sans (copie modifiée par quelqu'un d'autre) : les mises à jour sont alors vérifiées comme avant.
QByteArray clePublique();

// Vraie si « signatureBase64 » (r||s, 64 octets en base64) est la signature de « donnees » par la clé privée qui va
// avec « clePem » (clé publique PEM, SubjectPublicKeyInfo, courbe P-256).
bool verifier(const QByteArray &donnees, const QByteArray &signatureBase64, const QByteArray &clePem);

// Contenu d'un « pixane-maj.json » vérifié : l'empreinte et la taille du fichier « nom » pour ce produit et cette
// version. false si le manifeste ne parle pas de ce produit, de cette version ou de ce fichier.
bool fichierDuManifeste(const QByteArray &manifeste, const QString &produit, const QString &version, const QString &nom,
                        QString *empreinte, qint64 *taille);

} // namespace signature
