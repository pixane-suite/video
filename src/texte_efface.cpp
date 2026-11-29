#include "texte_efface.h"

#include "dossiers.h"
#include "modeles_ia.h"

#include <QCoreApplication>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include <cmath>
#include <cstring>

namespace {
QString tr(const char *texte)
{
    return QCoreApplication::translate("texteefface", texte);
}
} // namespace

namespace texteefface {

bool Couche::vide() const
{
    if (!zones.isEmpty())
        return false;
    if (pinceau.isNull())
        return true;
    const QImage g = pinceau.convertToFormat(QImage::Format_Grayscale8);
    for (int y = 0; y < g.height(); ++y) {
        const uchar *l = g.constScanLine(y);
        for (int x = 0; x < g.width(); ++x)
            if (l[x] > 127)
                return false;
    }
    return true;
}

bool Couche::limiter(double &a, double &b) const
{
    if (debut >= 0)
        a = std::max(a, debut);
    if (fin >= 0)
        b = std::min(b, fin);
    return b >= a;
}

QString pinceauVersTexte(const QImage &pinceau)
{
    if (pinceau.isNull())
        return {};
    QByteArray png;
    QBuffer b(&png);
    b.open(QIODevice::WriteOnly);
    pinceau.convertToFormat(QImage::Format_Grayscale8).save(&b, "PNG");
    return QString::fromLatin1(png.toBase64());
}

QImage pinceauDepuisTexte(const QString &texte)
{
    if (texte.isEmpty())
        return {};
    QImage i;
    i.loadFromData(QByteArray::fromBase64(texte.toLatin1()), "PNG");
    return i.isNull() ? QImage() : i.convertToFormat(QImage::Format_Grayscale8);
}

// Empreinte d'une zone peinte (pour le nom du résultat).
static QString empreintePinceau(const QImage &pinceau)
{
    if (pinceau.isNull())
        return {};
    const QImage g = pinceau.convertToFormat(QImage::Format_Grayscale8);
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QByteArray::number(g.width()) + 'x' + QByteArray::number(g.height()));
    for (int y = 0; y < g.height(); ++y)
        h.addData(QByteArrayView(reinterpret_cast<const char *>(g.constScanLine(y)), g.width()));
    return QStringLiteral("|p") + QString::fromLatin1(h.result().toHex().left(16));
}

QString nomMode(int mode)
{
    return mode == 1 ? QStringLiteral("bloc") : mode == 2 ? QStringLiteral("rectangle") : QStringLiteral("lettres");
}

static QString zonesTexte(const QVector<QRectF> &zones)
{
    QStringList l;
    for (const QRectF &z : zones)
        l << QStringLiteral("%1,%2,%3,%4")
                 .arg(z.left(), 0, 'f', 5)
                 .arg(z.top(), 0, 'f', 5)
                 .arg(z.right(), 0, 'f', 5)
                 .arg(z.bottom(), 0, 'f', 5);
    return l.join(QLatin1Char(';'));
}

QVector<Couche> partiesSuivantes(const QVector<Couche> &couches, int rang)
{
    QVector<Couche> res;
    for (int i = rang + 1; i < couches.size() && couches[i].suite; ++i)
        res << couches[i];
    return res;
}

QString chemin(const QString &source, const QVector<QRectF> &zones, int mode)
{
    return chemin(source, QVector<Couche>{Couche{zones, mode}}, 0);
}

QString chemin(const QString &source, const QVector<Couche> &couches, int rang)
{
    // la 1re couche garde la même clé qu'avant les couches (résultats déjà calculés toujours bons)
    QString texte;
    for (int i = 0; i <= rang && i < couches.size(); ++i) {
        texte += (i ? QStringLiteral("#") : QString()) + nomMode(couches[i].mode) + QLatin1Char('|')
                 + zonesTexte(couches[i].zones) + empreintePinceau(couches[i].pinceau);
        if (couches[i].debut >= 0 || couches[i].fin >= 0) // partie choisie : un autre résultat
            texte += QStringLiteral("|t%1-%2").arg(couches[i].debut, 0, 'f', 3).arg(couches[i].fin, 0, 'f', 3);
    }
    // les parties suivantes de la série comptent aussi (rien n'y est pris comme décor)
    for (const Couche &c : partiesSuivantes(couches, rang))
        texte += QStringLiteral("+") + zonesTexte(c.zones) + empreintePinceau(c.pinceau)
                 + QStringLiteral("|t%1-%2").arg(c.debut, 0, 'f', 3).arg(c.fin, 0, 'f', 3);
    const QByteArray cle = texte.toUtf8();
    const QString h = QString::fromLatin1(QCryptographicHash::hash(cle, QCryptographicHash::Sha1).toHex().left(12));
    return dossiers::travail(QStringLiteral("texte")) + QLatin1Char('/') + dossiers::empreinte(source) + QLatin1Char('-')
           + h + QStringLiteral(".texte");
}

bool pret(const QString &fichier, double t0, double t1)
{
    QFile f(fichier);
    if (f.size() < 48 || !f.open(QIODevice::ReadOnly))
        return false;
    char entete[24];
    if (f.read(entete, 24) != 24 || std::memcmp(entete, "PXTEXT01", 8) != 0)
        return false;
    double ips = 0;
    std::memcpy(&ips, entete + 16, 8);
    if (!f.seek(f.size() - 24))
        return false;
    char fin[24];
    if (f.read(fin, 24) != 24 || std::memcmp(fin + 16, "PXTEXT01", 8) != 0 || ips <= 0)
        return false;
    qint32 premiere = 0;
    quint32 nombre = 0;
    std::memcpy(&premiere, fin + 8, 4);
    std::memcpy(&nombre, fin + 12, 4);
    // une image de tolérance aux bords (arrondis)
    return premiere <= std::lround(std::min(t0, t1) * ips) + 1
           && premiere + qint64(nombre) - 1 >= std::lround(std::max(t0, t1) * ips) - 1;
}

bool reperer(const QString &source, double seconde, QString &image, QVector<QRectF> &zones, QString &erreur,
             const QStringList &avant, bool chercher)
{
    zones.clear();
    image = dossiers::travail(QStringLiteral("texte")) + QStringLiteral("/image-reperage.jpg");
    QDir().mkpath(QFileInfo(image).path());
    QFile::remove(image);
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
            QStringList{QStringLiteral("reperer"), source, QString::number(seconde, 'f', 3),
                        chercher ? modelesia::chemin(modelesia::reperageTexte()) : QStringLiteral("-"), image}
                + avant);
    if (!p.waitForFinished(120000)) {
        p.kill();
        erreur = tr("Le repérage ne répond pas.");
        return false;
    }
    const QStringList lignes = QString::fromUtf8(p.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &l : lignes) {
        const QStringList m = l.trimmed().split(QLatin1Char(' '));
        if (m.size() == 5 && m[0] == QLatin1String("zone"))
            zones << QRectF(QPointF(m[1].toDouble(), m[2].toDouble()), QPointF(m[3].toDouble(), m[4].toDouble()));
    }
    if (p.exitCode() != 0 || !QFileInfo::exists(image)) {
        erreur = lignes.isEmpty() ? QString() : lignes.last().trimmed();
        return false;
    }
    return true;
}

} // namespace texteefface

FileTextes::FileTextes(QObject *parent)
    : QObject(parent)
{
}

FileTextes::~FileTextes()
{
    toutArreter();
}

bool FileTextes::attendu(const QString &fichier) const
{
    if (m_actuel.fichier == fichier)
        return true;
    for (const auto &t : m_file)
        if (t.fichier == fichier)
            return true;
    return false;
}

int FileTextes::restantes() const
{
    return int(m_file.size()) + (m_processus ? 1 : 0);
}

void FileTextes::demander(const texteefface::Travail &t)
{
    if (t.source.isEmpty() || (t.zones.isEmpty() && t.pinceau.isNull()) || attendu(t.fichier))
        return;
    if (texteefface::pret(t.fichier, t.t0, t.t1)) {
        emit pret(t.fichier);
        return;
    }
    m_file << t;
    emit avance();
    suivante();
}

void FileTextes::suivante()
{
    if (m_processus || m_file.isEmpty())
        return;
    m_actuel = m_file.takeFirst();
    m_pourcent = 0;
    m_journal.clear();
    QDir().mkpath(QFileInfo(m_actuel.fichier).path());
    QStringList arguments = m_actuel.avant;
    if (!m_actuel.pinceau.isNull()) { // zone peinte : image à côté du résultat
        // PGM : image en gris toute simple (OpenCV de pixane-ia est compilé sans PNG)
        const QString png = m_actuel.fichier + QStringLiteral(".pinceau.pgm");
        m_actuel.pinceau.convertToFormat(QImage::Format_Grayscale8).save(png, "PGM");
        arguments.prepend(QStringLiteral("pinceau=") + png);
    }
    if (m_actuel.debut >= 0)
        arguments.prepend(QStringLiteral("debut=%1").arg(m_actuel.debut, 0, 'f', 3));
    if (m_actuel.fin >= 0)
        arguments.prepend(QStringLiteral("fin=%1").arg(m_actuel.fin, 0, 'f', 3));
    for (int i = 0; i < m_actuel.interdits.size(); ++i) {
        const auto &c = m_actuel.interdits[i];
        QString pgm;
        if (!c.pinceau.isNull()) {
            pgm = m_actuel.fichier + QStringLiteral(".pinceau%1.pgm").arg(i + 1);
            c.pinceau.convertToFormat(QImage::Format_Grayscale8).save(pgm, "PGM");
        }
        arguments.prepend(QStringLiteral("interdit=%1|%2|%3|%4")
                              .arg(QString::number(c.debut, 'f', 3), QString::number(c.fin, 'f', 3),
                                   texteefface::zonesTexte(c.zones), pgm));
    }
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_processus && m_processus->canReadLine()) {
            const QString ligne = QString::fromUtf8(m_processus->readLine()).trimmed();
            m_journal += ligne + QLatin1Char('\n');
            if (ligne.startsWith(QLatin1String("progression "))) {
                m_pourcent = ligne.mid(12).toInt();
                emit avance();
            }
        }
    });
    connect(m_processus, &QProcess::finished, this, [this](int code) { termine(code); });
    m_processus->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
                       QStringList{QStringLiteral("texte"), m_actuel.source, modelesia::chemin(modelesia::reperageTexte()),
                        modelesia::chemin(modelesia::lama()), m_actuel.fichier, QString::number(m_actuel.t0, 'f', 3),
                        QString::number(m_actuel.t1, 'f', 3), texteefface::nomMode(m_actuel.mode),
                        texteefface::zonesTexte(m_actuel.zones)}
                           + arguments);
    emit avance();
}

void FileTextes::termine(int code)
{
    const texteefface::Travail t = m_actuel;
    if (m_processus) {
        m_processus->deleteLater();
        m_processus = nullptr;
    }
    QFile::remove(t.fichier + QStringLiteral(".pinceau.pgm"));
    for (int i = 0; i < t.interdits.size(); ++i)
        QFile::remove(t.fichier + QStringLiteral(".pinceau%1.pgm").arg(i + 1));
    m_actuel = {};
    m_pourcent = 0;
    if (code == 0 && texteefface::pret(t.fichier, t.t0, t.t1))
        emit pret(t.fichier);
    else
        emit echec(t.fichier, m_journal.trimmed().section(QLatin1Char('\n'), -1));
    emit avance();
    suivante();
}

void FileTextes::toutArreter()
{
    m_file.clear();
    if (m_processus) {
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        delete m_processus;
        m_processus = nullptr;
    }
    m_actuel = {};
    m_pourcent = 0;
    emit avance();
}
