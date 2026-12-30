#include "projets_motion.h"
#include <QStandardPaths>

#include "dossiers.h"
#include "journal_bord.h"
#include "titres.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcess>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>

#include <algorithm>
#include <memory>

namespace projets_motion {

namespace {
int g_calculs = 0;

const char *const CONTEXTE = "projets_motion";

QString tr(const char *s)
{
    return QCoreApplication::translate(CONTEXTE, s);
}

// Identifiant de l'installateur de Pixane Motion (installateur\PixaneMotion.iss)
const QString APPID = QStringLiteral("{57F875AF-6D54-48FD-A923-E1A15FA8F71D}_is1");

// fenêtres possibles (pas dans les essais sans fenêtre, lancés avec QGuiApplication)
bool fenetres()
{
    return qobject_cast<QApplication *>(QCoreApplication::instance()) != nullptr;
}

bool contientExport(const QString &d)
{
    return !d.isEmpty() && QFileInfo::exists(QDir(d).filePath(QStringLiteral("pixane-motion-export.exe")));
}

} // namespace

bool estProjet(const QString &fichier)
{
    return fichier.endsWith(QLatin1String(".pixmot"), Qt::CaseInsensitive);
}

QString dossierMotion()
{
    // essais : PIXANE_MOTION=<dossier> (par exemple le dossier build de Pixane Motion)
    if (const QString d = qEnvironmentVariable("PIXANE_MOTION"); contientExport(d))
        return QDir::cleanPath(d);
    // installé pour soi, pour tous (inscription de l'installateur), ou à côté de Pixane Video dans le dossier de la Suite ;
    // installé à plusieurs endroits : le plus récent
    QStringList dossiers;
    for (const char *racine : {"HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE"}) {
        QSettings r(QStringLiteral("%1\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\%2")
                        .arg(QLatin1String(racine), APPID),
                    QSettings::Registry64Format);
        dossiers << r.value("Inno Setup: App Path").toString();
    }
    dossiers << QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../Pixane Motion"));
    QString choisi;
    QDateTime date;
    for (const QString &d : std::as_const(dossiers)) {
        if (!contientExport(d))
            continue;
        const QDateTime q = QFileInfo(QDir(d).filePath(QStringLiteral("pixane-motion-export.exe"))).lastModified();
        if (choisi.isEmpty() || q > date) {
            choisi = QDir::cleanPath(d);
            date = q;
        }
    }
    return choisi;
}

Reglables reglables(const QString &pixmot)
{
    Reglables r;
    QFile f(pixmot);
    if (!f.open(QIODevice::ReadOnly))
        return r;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QString active = o["active"].toString();
    const QJsonArray comps = o["compositions"].toArray();
    for (const QJsonValue &v : comps) {
        const QJsonObject c = v.toObject();
        if (c["id"].toString() == active || (active.isEmpty() && v == comps.first())) {
            r.publiees = c["publiees"].toArray();
            r.duree = c["duree"].toDouble();
            r.protege_debut = c["protege_debut"].toDouble();
            r.protege_fin = c["protege_fin"].toDouble();
            r.ips = c["ips"].toDouble(30);
            r.largeur = c["largeur"].toInt(1920);
            r.hauteur = c["hauteur"].toInt(1080);
            break;
        }
    }
    return r;
}

double echelle(const QString &pixmot, QSize montage, const QString &cadrage)
{
    const Reglables r = reglables(pixmot);
    if (montage.isEmpty() || r.largeur <= 0 || r.hauteur <= 0 || cadrage == QLatin1String("origine"))
        return 1;
    const double x = double(montage.width()) / r.largeur, y = double(montage.height()) / r.hauteur;
    const double e = std::clamp(cadrage == QLatin1String("remplir") ? std::max(x, y) : std::min(x, y), 1.0, 4.0); // 4 : limite de Motion
    return e < 1.01 ? 1 : e;
}

QString rendu(const QString &pixmot, const Choix &choix)
{
    QString nom = QStringLiteral("motion/") + dossiers::empreinte(pixmot);
    QByteArray c;
    if (!choix.vide())                          // d'autres choix : un autre fichier calculé
        c = QJsonDocument(choix.reglages).toJson(QJsonDocument::Compact) + "|" + QByteArray::number(choix.duree, 'g', 12);
    if (choix.echelle > 1)
        c += "|x" + QByteArray::number(choix.echelle, 'f', 4);
    if (const QString motion = dossierMotion(); !motion.isEmpty()) // Pixane Motion mis à jour : son dessin a pu changer
        c += "|" + dossiers::empreinte(QDir(motion).filePath(QStringLiteral("pixane-motion-export.exe"))).toUtf8();
    if (!c.isEmpty()) {
        nom += QLatin1Char('_') + QString::fromLatin1(QCryptographicHash::hash(c, QCryptographicHash::Sha1).toHex().left(12));
    }
    const QString d = dossiers::travail(nom);
    return QDir(d).filePath(QFileInfo(pixmot).completeBaseName() + QStringLiteral(".mov"));
}

Choix choixDe(const QString &fichier)
{
    Choix c;
    QFile f(QFileInfo(fichier).absoluteDir().filePath(QStringLiteral("choix.json")));
    if (QFileInfo(fichier).absolutePath().contains(QLatin1String("/motion/")) && f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        c.reglages = o["reglages"].toObject();
        c.duree = o["duree"].toDouble();
        c.echelle = std::max(1.0, o["echelle"].toDouble(1));
    }
    return c;
}

QString source(const QString &fichier)
{
    QFile f(QFileInfo(fichier).absoluteDir().filePath(QStringLiteral("source.txt")));
    if (!QFileInfo(fichier).absolutePath().contains(QLatin1String("/motion/")) || !f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll()).trimmed();
}

QString calculer(const QString &pixmot, QWidget *parent, const Choix &choix, bool muet)
{
    const QString sortie = rendu(pixmot, choix);
    if (QFileInfo::exists(sortie))
        return sortie;
    const QString motion = dossierMotion();
    if (motion.isEmpty()) {
        jb::ecrire(jb::Partie::Projet, jb::Niveau::Attention, "projet Pixane Motion %s : Pixane Motion introuvable", qUtf8Printable(pixmot));
        if (fenetres() && !muet)
            QMessageBox::information(parent, QStringLiteral("Pixane Video"),
                                 tr("« %1 » est un projet Pixane Motion. Pour le poser dans le montage, installez Pixane "
                                    "Motion (Suite Pixane) : Pixane Video lui demande de calculer l'animation.")
                                     .arg(QFileInfo(pixmot).fileName()));
        return {};
    }
    const QString dossier = QFileInfo(sortie).absolutePath();
    const QString reglages = QDir(dossier).filePath(QStringLiteral("reglages.json"));
    const QString stop = reglages + QStringLiteral(".stop");
    QFile::remove(stop);
    {
        QFile f(reglages);
        if (!f.open(QIODevice::WriteOnly))
            return {};
        // ProRes 4444 : transparence gardée, qualité de montage ; le son seulement si la composition en a
        f.write(QJsonDocument(QJsonObject{{"format", "mov_prores_4444"}, {"fichier", QDir::toNativeSeparators(sortie)},
                                          {"alpha", true}, {"son", true}, {"qualite", 90}, {"echelle", choix.echelle},
                                          {"reglages", choix.reglages}, {"duree", choix.duree}})
                    .toJson());
    }
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "calcul du projet Pixane Motion %s", qUtf8Printable(pixmot));

    std::unique_ptr<QProgressDialog> avance;
    if (fenetres()) {
        avance = std::make_unique<QProgressDialog>(tr("Pixane Motion calcule « %1 »…").arg(QFileInfo(pixmot).fileName()),
                                                   tr("Annuler"), 0, 0, parent);
        avance->setWindowTitle(QStringLiteral("Pixane Video"));
        avance->setWindowModality(Qt::WindowModal);
        avance->setMinimumDuration(300);
    }
    QProcess p;
    p.setProcessChannelMode(QProcess::SeparateChannels);
    QString erreur, ligne;
    bool fini = false;
    QEventLoop boucle;
    QObject::connect(&p, &QProcess::readyReadStandardOutput, &p, [&] {
        while (p.canReadLine()) {
            ligne = QString::fromUtf8(p.readLine()).trimmed();
            if (ligne.startsWith(QLatin1String("PROGRES "))) {
                const QStringList v = ligne.split(' ');
                if (v.size() == 3 && avance) {
                    avance->setMaximum(v[2].toInt());
                    avance->setValue(v[1].toInt());
                }
            } else if (ligne.startsWith(QLatin1String("FINI"))) {
                fini = true;
            } else if (ligne.startsWith(QLatin1String("ERREUR "))) {
                erreur = ligne.mid(7);
            }
        }
    });
    QObject::connect(&p, &QProcess::finished, &boucle, &QEventLoop::quit);
    QObject::connect(&p, &QProcess::errorOccurred, &boucle, [&](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            erreur = p.errorString();
            boucle.quit();
        }
    });
    if (avance)
        QObject::connect(avance.get(), &QProgressDialog::canceled, &p, [&] {
            QFile s(stop);
            (void)s.open(QIODevice::WriteOnly); // pixane-motion-export s'arrête entre deux images
        });
    p.setWorkingDirectory(motion);
    p.start(QDir(motion).filePath(QStringLiteral("pixane-motion-export.exe")),
            {QDir::toNativeSeparators(pixmot), QDir::toNativeSeparators(reglages)});
    boucle.exec();
    if (avance)
        avance->reset();
    const bool annule = QFile::exists(stop);
    QFile::remove(stop);
    QFile::remove(reglages);
    if (fini && !annule && p.exitCode() == 0 && QFileInfo::exists(sortie)) {
        QFile f(QDir(dossier).filePath(QStringLiteral("source.txt")));
        if (f.open(QIODevice::WriteOnly))
            f.write(QDir::fromNativeSeparators(QFileInfo(pixmot).absoluteFilePath()).toUtf8());
        if (!choix.vide() || choix.echelle > 1) {
            QFile c(QDir(dossier).filePath(QStringLiteral("choix.json")));
            if (c.open(QIODevice::WriteOnly))
                c.write(QJsonDocument(QJsonObject{{"reglages", choix.reglages}, {"duree", choix.duree}, {"echelle", choix.echelle}}).toJson());
        }
        jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "projet Pixane Motion calculé : %s", qUtf8Printable(sortie));
        ++g_calculs;
        return sortie;
    }
    QFile::remove(sortie);
    if (!annule) {
        jb::ecrire(jb::Partie::Projet, jb::Niveau::Erreur, "calcul du projet Pixane Motion impossible : %s", qUtf8Printable(erreur));
        if (fenetres() && !muet)
            QMessageBox::warning(parent, QStringLiteral("Pixane Video"),
                             tr("Pixane Motion n'a pas pu calculer « %1 » :\n%2")
                                 .arg(QFileInfo(pixmot).fileName(), erreur.isEmpty() ? tr("erreur inconnue") : erreur));
    }
    return {};
}

int calculs()
{
    return g_calculs;
}

bool ouvrirDansMotion(const QString &pixmot)
{
    const QString motion = dossierMotion();
    if (qEnvironmentVariableIsSet("PIXANE_TUTO")) // captures des tutoriels : rien ne s'ouvre
        return !motion.isEmpty();
    return !motion.isEmpty() &&
           QProcess::startDetached(QDir(motion).filePath(QStringLiteral("Pixane Motion.exe")),
                                   {QDir::toNativeSeparators(pixmot)}, motion);
}

QString contenu(const QString &pixmot)
{
    QFile f(pixmot);
    return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha1).toHex()) : QString();
}

QString creerPourClip(const ClipVideo &c, const QString &dossier, int *decalage)
{
    if (c.affichee.isEmpty() || c.taille.isEmpty() || c.ips <= 0 || c.sortie < c.entree || !QDir().mkpath(dossier))
        return {};
    const int debut = std::max(0, c.entree - c.marge), fin = std::max(c.sortie, std::min(c.dureeSource - 1, c.sortie + c.marge));
    const double duree = (fin - debut + 1) / c.ips;
    // téléphone tourné : l'image lue par Pixane Motion est déjà redressée ; pixels non carrés : élargie par l'échelle
    QSize lue = c.taille;
    if ((lue.width() > lue.height()) != (c.affichee.width() > c.affichee.height()))
        lue.transpose();
    // cadences différentes : le montage montre l'image la plus proche, Pixane Motion la dernière commencée ; une demi-image d'avance
    // et les deux montrent la même
    const double avance = c.ipsFichier > 0 && std::abs(c.ipsFichier - c.ips) > 0.01 ? 0.5 / c.ipsFichier : 0;
    const QString fichier = QDir::fromNativeSeparators(QFileInfo(c.fichier).absoluteFilePath());
    const double w = c.affichee.width(), h = c.affichee.height();
    QJsonObject calque{{"id", "cvideo"}, {"nom", QFileInfo(fichier).fileName()}, {"genre", "video"}, {"fichier", fichier},
                       {"debut", -debut / c.ips - avance}, {"entree", 0}, {"sortie", duree}, {"largeur", lue.width()}, {"hauteur", lue.height()},
                       {"etiquette", "#4f7cff"},
                       {"transformation", QJsonObject{{"ancrage", QJsonArray{lue.width() / 2.0, lue.height() / 2.0}},
                                                      {"position", QJsonArray{w / 2, h / 2}},
                                                      {"echelle", QJsonArray{100.0 * w / lue.width(), 100.0 * h / lue.height()}},
                                                      {"rotation", QJsonArray{0}},
                                                      {"opacite", QJsonArray{100}}}},
                       {"volume", QJsonArray{0}}};
    QJsonObject comp{{"id", "cclip"}, {"nom", c.nom}, {"largeur", c.affichee.width()}, {"hauteur", c.affichee.height()},
                     {"ips", c.ips}, {"duree", duree}, {"fond", "#000000"}, {"calques", QJsonArray{calque}}};
    if (c.bits > 8)
        comp["profondeur"] = 16;
    if (debut < c.entree || fin > c.sortie)
        comp["marqueurs"] = QJsonArray{
            QJsonObject{{"temps", (c.entree - debut) / c.ips}, {"nom", tr("Début du clip")}, {"couleur", "#ffc400"}},
            QJsonObject{{"temps", (c.sortie + 1 - debut) / c.ips}, {"nom", tr("Fin du clip")}, {"couleur", "#ffc400"}}};
    const QJsonObject media{{"id", "mvideo"}, {"fichier", fichier}, {"nom", QFileInfo(fichier).fileName()}, {"largeur", lue.width()},
                            {"hauteur", lue.height()}, {"duree", c.dureeSource / c.ips}, {"ips", c.ipsFichier}, {"audio", c.son}};
    QString nom = c.nom;
    nom.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]")), QStringLiteral("_"));
    nom = nom.left(80).trimmed();
    while (nom.endsWith(QLatin1Char('.')))
        nom.chop(1);
    if (nom.isEmpty())
        nom = QStringLiteral("clip");
    QString chemin = QDir(dossier).filePath(nom + QStringLiteral(".pixmot"));
    for (int n = 2; QFileInfo::exists(chemin); ++n)
        chemin = QDir(dossier).filePath(QStringLiteral("%1 (%2).pixmot").arg(nom).arg(n));
    QSaveFile f(chemin);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write(QJsonDocument(QJsonObject{{"logiciel", "Pixane Motion"}, {"format", 1}, {"active", "cclip"},
                                      {"compositions", QJsonArray{comp}}, {"medias", QJsonArray{media}}}).toJson());
    if (!f.commit())
        return {};
    if (decalage)
        *decalage = debut;
    return QFileInfo(chemin).absoluteFilePath();
}

QString dossierModeles()
{
    const QString essai = qEnvironmentVariable("PIXANE_MODELES_TITRES");
    if (!essai.isEmpty())
        return essai;
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/modeles-titres");
}

QStringList modeles()
{
    QStringList r;
    const QDir d(dossierModeles());
    for (const QFileInfo &f : d.entryInfoList({QStringLiteral("*.pixmot")}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        r << f.absoluteFilePath();
    return r;
}

Genre genre(const QString &chemin)
{
    if (chemin == QLatin1String("texte") || chemin.startsWith(QLatin1String("champ:")))
        return Genre::Texte;
    if (chemin == QLatin1String("image"))
        return Genre::Image;
    if (chemin == QLatin1String("police"))
        return Genre::Police;
    if (chemin == QLatin1String("couleur") || chemin == QLatin1String("couleur2") || chemin == QLatin1String("couleur_contour"))
        return Genre::Couleur;
    return Genre::Nombres;
}

static QString fichierOptions(const QString &pixmot)
{
    return QDir(dossierModeles()).filePath(QFileInfo(pixmot).completeBaseName() + QStringLiteral(".options"));
}

void garderOptions(const QString &pixmot, const Choix &choix)
{
    if (QFileInfo(pixmot).absolutePath().compare(QFileInfo(fichierOptions(pixmot)).absolutePath(), Qt::CaseInsensitive) != 0)
        return; // un projet, pas un modèle
    QJsonObject o = choix.reglages;
    for (const QJsonValue &v : reglables(pixmot).publiees)
        if (genre(v.toObject()["chemin"].toString()) == Genre::Texte)
            o.remove(v.toObject()["nom"].toString());
    QSaveFile f(fichierOptions(pixmot));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(o).toJson());
        f.commit();
    }
}

Choix choixNeuf(const QString &pixmot, const QString &nomVideo)
{
    Choix c;
    const QJsonArray publiees = reglables(pixmot).publiees;
    QFile f(fichierOptions(pixmot));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue &v : publiees) // le modèle a pu changer : seulement ce qu'il publie encore
            if (const QString nom = v.toObject()["nom"].toString(); o.contains(nom))
                c.reglages[nom] = o[nom];
    }
    QString artiste, titre, annee;
    titres::lireNomClip(nomVideo, artiste, titre, annee);
    if (artiste.isEmpty() && titre.isEmpty())
        return c;
    for (const QJsonValue &v : publiees) {
        if (genre(v.toObject()["chemin"].toString()) != Genre::Texte)
            continue;
        const QString nom = v.toObject()["nom"].toString();
        auto parle = [&](std::initializer_list<const char *> mots) {
            return std::any_of(mots.begin(), mots.end(), [&](const char *m) { return nom.contains(QString::fromUtf8(m), Qt::CaseInsensitive); });
        };
        if (parle({"artist"})) // artiste, artist
            c.reglages[nom] = artiste;
        else if (parle({"année", "annee", "year"}))
            c.reglages[nom] = annee;
        else if (parle({"titre", "title", "morceau", "chanson", "song"}) && !parle({"sous", "sub"}))
            c.reglages[nom] = titre;
    }
    return c;
}

QPixmap vignette(const QString &pixmot)
{
    QPixmap p;
    QFile f(pixmot);
    if (f.open(QIODevice::ReadOnly))
        p.loadFromData(QByteArray::fromBase64(QJsonDocument::fromJson(f.readAll()).object()["vignette"].toString().toLatin1()));
    if (p.isNull())
        p.load(QFileInfo(pixmot).absoluteDir().filePath(QFileInfo(pixmot).completeBaseName() + QStringLiteral(".png")));
    return p;
}

QString ajouterModele(const QString &fichier)
{
    QFile f(fichier);
    if (!estProjet(fichier) || !f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray contenu = f.readAll();
    if (QJsonDocument::fromJson(contenu).object()["compositions"].toArray().isEmpty())
        return {};
    QDir().mkpath(dossierModeles());
    const QString cible = QDir(dossierModeles()).filePath(QFileInfo(fichier).fileName());
    if (QFileInfo(cible) == QFileInfo(fichier))
        return cible;
    QSaveFile s(cible);
    if (!s.open(QIODevice::WriteOnly) || s.write(contenu) != contenu.size() || !s.commit())
        return {};
    return cible;
}

bool enleverModele(const QString &pixmot)
{
    const QString base = QFileInfo(pixmot).absoluteDir().filePath(QFileInfo(pixmot).completeBaseName());
    if (QFileInfo(pixmot).absolutePath().compare(QFileInfo(fichierOptions(pixmot)).absolutePath(), Qt::CaseInsensitive) != 0
        || !QFile::remove(pixmot))
        return false;
    QFile::remove(base + QStringLiteral(".png"));
    QFile::remove(fichierOptions(pixmot));
    return true;
}

QJsonObject versJson(const QString &fichier)
{
    const QString s = source(fichier);
    if (s.isEmpty())
        return {};
    const Choix c = choixDe(fichier);
    return {{"source", s}, {"reglages", c.reglages}, {"duree", c.duree}, {"echelle", c.echelle}};
}

void retrouver(QJsonObject &montage, QWidget *parent, bool muet, const QString &dossier)
{
    QHash<QString, QString> refaits; // ancien chemin -> nouveau (vide : impossible)
    QJsonArray clips = montage["clips"].toArray();
    bool dedans = false;
    for (qsizetype i = 0; i < clips.size(); ++i) // éléments fusionnés : leurs clips aussi
        if (QJsonObject c = clips[i].toObject(); c.contains("contenu")) {
            QJsonObject k = c["contenu"].toObject();
            retrouver(k, parent, muet, dossier);
            c["contenu"] = k;
            clips[i] = c;
            dedans = true;
        }
    if (dedans)
        montage["clips"] = clips;
    for (const QJsonValue &v : clips) {
        const QJsonObject c = v.toObject(), m = c["motion"].toObject();
        const QString chemin = c["chemin"].toString();
        if (m.isEmpty() || refaits.contains(chemin) || QFileInfo::exists(chemin))
            continue;
        Choix choix;
        choix.reglages = m["reglages"].toObject();
        choix.duree = m["duree"].toDouble();
        choix.echelle = std::max(1.0, m["echelle"].toDouble(1));
        QString s = m["source"].toString();
        if (const QString l = c["lien_motion"].toObject()["projet_relatif"].toString(); !QFileInfo::exists(s) && !l.isEmpty() && !dossier.isEmpty())
            s = QDir::cleanPath(QDir(dossier).absoluteFilePath(l)); // projet déplacé avec ses clips Pixane Motion
        refaits[chemin] = QFileInfo::exists(s) && !dossierMotion().isEmpty() ? calculer(s, parent, choix, muet) : QString();
    }
    QJsonArray l;
    for (const QJsonValue &v : clips) {
        QJsonObject c = v.toObject();
        if (const QString n = refaits.value(c["chemin"].toString()); !n.isEmpty()) {
            c["chemin"] = n;
            c.remove("relatif");
        }
        l.append(c);
    }
    if (!refaits.isEmpty())
        montage["clips"] = l;
}

} // namespace projets_motion
