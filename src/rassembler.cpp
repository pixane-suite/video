#include "rassembler.h"

#include <functional>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>

namespace rassembler {

namespace {
QString tr(const char *texte)
{
    return QCoreApplication::translate("rassembler", texte);
}

QString cle(const QString &chemin)
{
    return QDir::cleanPath(QDir::fromNativeSeparators(chemin)).toLower();
}

// Copie par morceaux (pour suivre l'avancement et pouvoir arrêter).
bool copier(const QString &source, const QString &cible, qint64 &fait, qint64 total,
            const std::function<bool(qint64, qint64)> &avance, bool &annule)
{
    QFile in(source);
    if (!in.open(QIODevice::ReadOnly))
        return false;
    QSaveFile out(cible);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    QByteArray tampon;
    while (!(tampon = in.read(4 << 20)).isEmpty()) {
        if (out.write(tampon) != tampon.size())
            return false;
        fait += tampon.size();
        if (avance && !avance(fait, total)) {
            annule = true;
            out.cancelWriting();
            return false;
        }
    }
    return in.error() == QFile::NoError && out.commit();
}
} // namespace

QStringList fichiers(const QJsonObject &projet, qint64 *taille)
{
    QStringList l;
    QSet<QString> vus;
    auto ajouter = [&](const QString &c) {
        if (c.isEmpty() || vus.contains(cle(c)))
            return;
        vus.insert(cle(c));
        l << QDir::cleanPath(QDir::fromNativeSeparators(c));
    };
    std::function<void(const QJsonObject &)> ajouterClips = [&](const QJsonObject &montage) {
    for (const QJsonValue &v : montage.value("clips").toArray()) {
        const QJsonObject c = v.toObject();
        if (c.contains("contenu")) // élément fusionné
            ajouterClips(c.value("contenu").toObject());
        if (c.value("genre").toString() != QLatin1String("titre"))
            ajouter(c.value("chemin").toString());
        if (const QJsonObject l = c.value("lien_motion").toObject(); !l.isEmpty()) { // clip modifié dans Pixane Motion
            ajouter(l.value("projet").toString());
            ajouter(l.value("origine").toString());
        }
        ajouter(c.value("effets").toObject().value("lut").toString()); // LUT de l'étalonnage
    }
    };
    ajouterClips(projet.value("montage").toObject());
    for (const QJsonValue &v : projet.value("medias").toArray())
        ajouter(v.toString());
    if (taille) {
        *taille = 0;
        for (const QString &c : std::as_const(l))
            *taille += QFileInfo(c).size();
    }
    return l;
}

Bilan rassembler(const QJsonObject &projetDepart, const QString &dossier, const QString &nom,
                 const std::function<bool(qint64, qint64)> &avance)
{
    Bilan b;
    qint64 total = 0;
    const QStringList sources = fichiers(projetDepart, &total);
    const QDir racine(dossier);
    const QString sousDossier = QStringLiteral("Médias");
    if (!racine.mkpath(sousDossier)) {
        b.erreur = tr("Impossible de créer le dossier %1.").arg(QDir::toNativeSeparators(racine.filePath(sousDossier)));
        return b;
    }
    // nouveau chemin de chaque fichier (deux fichiers de même nom : « nom (2).ext »)
    QHash<QString, QString> nouveaux;
    QSet<QString> pris;
    qint64 fait = 0;
    for (const QString &source : sources) {
        const QFileInfo fi(source);
        if (!fi.exists()) {
            b.manquants << QDir::toNativeSeparators(source);
            continue;
        }
        QString nomFichier = fi.fileName();
        for (int n = 2; pris.contains(nomFichier.toLower()); ++n)
            nomFichier = fi.completeBaseName() + QStringLiteral(" (%1)").arg(n)
                         + (fi.suffix().isEmpty() ? QString() : QLatin1Char('.') + fi.suffix());
        pris.insert(nomFichier.toLower());
        const QString cible = racine.filePath(sousDossier + QLatin1Char('/') + nomFichier);
        nouveaux.insert(cle(source), cible);
        if (cle(cible) == cle(source)) { // déjà rassemblé à cet endroit
            fait += fi.size();
            continue;
        }
        // déjà copié une autre fois (même taille et date) : gardé
        const QFileInfo existant(cible);
        if (existant.exists() && existant.size() == fi.size() && existant.lastModified() >= fi.lastModified()) {
            fait += fi.size();
            if (avance && !avance(fait, total)) {
                b.annule = true;
                return b;
            }
            ++b.fichiers;
            b.octets += fi.size();
            continue;
        }
        if (!copier(source, cible, fait, total, avance, b.annule)) {
            if (!b.annule)
                b.erreur = tr("Impossible de copier %1 vers %2 (disque plein ?).")
                               .arg(QDir::toNativeSeparators(source), QDir::toNativeSeparators(cible));
            return b;
        }
        QFile(cible).setFileTime(fi.lastModified(), QFileDevice::FileModificationTime);
        ++b.fichiers;
        b.octets += fi.size();
    }

    // le projet, avec les nouveaux chemins (et chemins relatifs : le dossier peut être déplacé)
    QJsonObject projet = projetDepart;
    projet.remove("projet");
    QJsonObject montage = projet.value("montage").toObject();
    std::function<QJsonArray(const QJsonArray &)> deplacer = [&](const QJsonArray &anciens) {
    QJsonArray clips;
    for (const QJsonValue &v : anciens) {
        QJsonObject c = v.toObject();
        if (c.contains("contenu")) {
            QJsonObject k = c.value("contenu").toObject();
            k.insert("clips", deplacer(k.value("clips").toArray()));
            c.insert("contenu", k);
        }
        const QString n = nouveaux.value(cle(c.value("chemin").toString()));
        if (!n.isEmpty()) {
            c.insert("chemin", n);
            c.insert("relatif", racine.relativeFilePath(n));
        }
        if (QJsonObject l = c.value("lien_motion").toObject(); !l.isEmpty()) {
            for (const char *q : {"projet", "origine"})
                if (const QString p = nouveaux.value(cle(l.value(QLatin1String(q)).toString())); !p.isEmpty()) {
                    l.insert(QLatin1String(q), p);
                    l.insert(QLatin1String(q) + QStringLiteral("_relatif"), racine.relativeFilePath(p));
                }
            c.insert("lien_motion", l);
        }
        QJsonObject effets = c.value("effets").toObject();
        if (const QString l = nouveaux.value(cle(effets.value("lut").toString())); !l.isEmpty()) {
            effets.insert("lut", l);
            c.insert("effets", effets);
        }
        clips.append(c);
    }
    return clips;
    };
    montage.insert("clips", deplacer(montage.value("clips").toArray()));
    projet.insert("montage", montage);
    QJsonArray medias;
    for (const QJsonValue &v : projet.value("medias").toArray()) {
        const QString n = nouveaux.value(cle(v.toString()));
        medias.append(n.isEmpty() ? v.toString() : n);
    }
    projet.insert("medias", medias);
    b.projet = racine.filePath(nom);
    QSaveFile f(b.projet);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(projet).toJson(QJsonDocument::Indented)) < 0
        || !f.commit()) {
        b.erreur = tr("Impossible d'écrire le projet %1.").arg(QDir::toNativeSeparators(b.projet));
        return b;
    }
    b.fini = true;
    return b;
}

} // namespace rassembler
