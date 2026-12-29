#include "texte_efface.h"

#include "moteur_ia.h"

#include "dossiers.h"
#include "modeles_ia.h"

#include <QCoreApplication>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QSettings>
#include <QFile>
#include <QFileInfo>
#include <QEventLoop>
#include <QProcess>
#include <QTimer>

#include <algorithm>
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

bool grandElement(const QVector<QRectF> &zones, const QImage &pinceau)
{
    double surface = pinceau.isNull() ? 0 : 1; // zone peinte : mesurée par pixane-ia
    for (const QRectF &z : zones)
        surface += z.width() * z.height();
    return surface >= 0.04;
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
        if (couches[i].suivi >= 0)
            texte += QStringLiteral("|s4%1-%2").arg(couches[i].fines ? QStringLiteral("f") : QString()).arg(couches[i].suivi, 0, 'f', 3);
    }
    // les parties suivantes de la série comptent aussi (rien n'y est pris comme décor)
    for (const Couche &c : partiesSuivantes(couches, rang))
        texte += QStringLiteral("+") + zonesTexte(c.zones) + empreintePinceau(c.pinceau)
                 + QStringLiteral("|t%1-%2").arg(c.debut, 0, 'f', 3).arg(c.fin, 0, 'f', 3)
                 + (c.suivi >= 0 ? QStringLiteral("|s4%1-%2").arg(c.fines ? QStringLiteral("f") : QString()).arg(c.suivi, 0, 'f', 3) : QString());
    // élément qui bouge redessiné par Flux Fill : un autre résultat
    // finition par l'IA vidéo (Wan VACE) : un autre résultat ; Flux Fill ne sert plus alors
    if (moteuria::finitionPossible())
        texte += moteuria::finitionRapide() ? QStringLiteral("|vace1r") : QStringLiteral("|vace1");
    else if (rang < couches.size() && couches[rang].suivi >= 0 && moteuria::affinagePossible())
        texte += QStringLiteral("|flux");
    auto fichier = [&source](const QString &cle) {
        const QString h = QString::fromLatin1(QCryptographicHash::hash(cle.toUtf8(), QCryptographicHash::Sha1).toHex().left(12));
        return dossiers::travail(QStringLiteral("texte")) + QLatin1Char('/') + dossiers::empreinte(source) + QLatin1Char('-')
               + h + QStringLiteral(".texte");
    };
    const QString normal = fichier(texte);
    // grand élément qui ne bouge pas : décor inventé une seule fois si le plan est fixe (ia_plaque.inc), un autre résultat ;
    // ce qui est déjà calculé dans un projet est gardé tel quel
    if (rang < couches.size() && couches[rang].mode == 2 && couches[rang].suivi < 0 && partiesSuivantes(couches, rang).isEmpty()
        && grandElement(couches[rang].zones, couches[rang].pinceau) && !QFileInfo::exists(normal))
        return fichier(texte + (moteuria::affinagePossible() ? QStringLiteral("|plaque1") : QStringLiteral("|plaque0")));
    return normal;
}

QString cheminMasques(const QString &source, const Couche &c)
{
    const QString texte = QStringLiteral("suivi2|") + zonesTexte(c.zones) + empreintePinceau(c.pinceau)
                          + QStringLiteral("|%1|%2|%3").arg(c.suivi, 0, 'f', 3).arg(c.debut, 0, 'f', 3).arg(c.fin, 0, 'f', 3);
    const QString h = QString::fromLatin1(QCryptographicHash::hash(texte.toUtf8(), QCryptographicHash::Sha1).toHex().left(12));
    return dossiers::travail(QStringLiteral("texte")) + QLatin1Char('/') + dossiers::empreinte(source) + QLatin1Char('-')
           + h + (c.fines ? QStringLiteral("-fines.masques") : QStringLiteral(".masques")); // « -fines » : connu de pixane-ia
}

QStringList commandeSuivi(const QString &source, const Couche &c, double t0, double t1, const QStringList &avant)
{
    const QString fichier = cheminMasques(source, c);
    QDir().mkpath(QFileInfo(fichier).path());
    QStringList a{QStringLiteral("suivre"), source, modelesia::dossier(), fichier, QString::number(t0, 'f', 3),
                  QString::number(t1, 'f', 3), QString::number(c.suivi, 'f', 3), zonesTexte(c.zones)};
    if (!c.pinceau.isNull()) {
        const QString pgm = fichier + QStringLiteral(".pgm");
        c.pinceau.convertToFormat(QImage::Format_Grayscale8).save(pgm, "PGM");
        a << QStringLiteral("pinceau=") + pgm;
    }
    return a + avant;
}

bool Suivi::ouvrir(const QString &fichier)
{
    z.clear();
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray b = f.readAll();
    auto u32 = [&b](qsizetype o) {
        quint32 v = 0;
        if (o + 4 <= b.size())
            std::memcpy(&v, b.constData() + o, 4);
        return v;
    };
    if (b.size() < 32 || !b.startsWith("PXMASQ01"))
        return false;
    taille = QSize(int(u32(8)), int(u32(12)));
    std::memcpy(&ips, b.constData() + 16, 8);
    premiere = int(u32(24));
    const quint32 n = u32(28);
    if (taille.width() <= 0 || taille.height() <= 0 || taille.width() > 8192 || taille.height() > 8192 || ips <= 0)
        return false;
    qsizetype o = 32;
    for (quint32 i = 0; i < n; ++i) {
        const qsizetype t = u32(o);
        if (o + 4 + t > b.size())
            return false;
        z << b.mid(o + 4, t);
        o += 4 + t;
    }
    return true;
}

QImage Suivi::masque(double seconde) const
{
    const int i = int(std::lround(seconde * ips)) - premiere;
    if (i < 0 || i >= z.size() || z[i].isEmpty())
        return {};
    // qUncompress attend la taille (grand-boutien) devant les données zlib
    const quint32 n = quint32(taille.width()) * quint32(taille.height());
    QByteArray d;
    for (int k = 3; k >= 0; --k)
        d += char((n >> (8 * k)) & 255);
    d = qUncompress(d + z[i]);
    if (quint32(d.size()) != n)
        return {};
    return QImage(reinterpret_cast<const uchar *>(d.constData()), taille.width(), taille.height(), taille.width(),
                  QImage::Format_Grayscale8)
        .copy();
}

int Suivi::absents() const
{
    return int(std::count_if(z.begin(), z.end(), [](const QByteArray &x) { return x.isEmpty(); }));
}

Controle lireControle(const QString &fichier)
{
    Controle c;
    QFile f(fichier + QStringLiteral(".controle"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text) || f.readLine().trimmed() != "PXCONTROLE01")
        return c;
    double ips = 0;
    while (!f.atEnd()) {
        const QList<QByteArray> m = f.readLine().trimmed().split(' ');
        if (m.size() == 2 && m[0] == "ips")
            ips = m[1].toDouble();
        else if (m.size() == 2 && m[0] == "immobile")
            c.immobile = m[1].toDouble();
        else if (m.size() == 4 && (m[0] == "revoir" || m[0] == "oubli") && ips > 0) {
            const Controle::Passage p{m[1].toInt() / ips, (m[2].toInt() + 1) / ips, m[3].toDouble()};
            (m[0] == "revoir" ? c.revoir : c.oubli) << p;
        }
    }
    c.lu = ips > 0;
    return c;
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
    // attente sans figer la fenêtre (préparer l'image avec les couches déjà enlevées peut prendre un moment)
    QEventLoop boucle;
    QTimer limite;
    limite.setSingleShot(true);
    QObject::connect(&p, &QProcess::finished, &boucle, &QEventLoop::quit);
    QObject::connect(&p, &QProcess::errorOccurred, &boucle, &QEventLoop::quit);
    QObject::connect(&limite, &QTimer::timeout, &boucle, &QEventLoop::quit);
    limite.start(120000);
    if (p.state() != QProcess::NotRunning)
        boucle.exec(QEventLoop::ExcludeUserInputEvents);
    if (p.state() != QProcess::NotRunning) {
        p.kill();
        p.waitForFinished(3000);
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
    , m_plusTard(QSettings().value("texte/plus_tard", false).toBool())
{
}

void FileTextes::remettre(bool plusTard)
{
    if (m_plusTard == plusTard)
        return;
    m_plusTard = plusTard;
    QSettings().setValue("texte/plus_tard", plusTard);
    emit avance();
    suivante();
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
    return int(m_file.size()) + (m_processus || m_prepare ? 1 : 0);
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
    if (m_processus || m_prepare || m_plusTard || m_file.isEmpty())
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
    if (m_actuel.suivi >= 0) {
        const texteefface::Couche c{m_actuel.zones, 2, m_actuel.pinceau, m_actuel.debut, m_actuel.fin, false, m_actuel.suivi,
                                    m_actuel.fines};
        arguments.prepend(QStringLiteral("suivre=%1|%2|%3")
                              .arg(modelesia::dossier(), QString::number(m_actuel.suivi, 'f', 3),
                                   texteefface::cheminMasques(m_actuel.source, c)));
    }
    if (m_actuel.debut >= 0)
        arguments.prepend(QStringLiteral("debut=%1").arg(m_actuel.debut, 0, 'f', 3));
    if (m_actuel.fin >= 0)
        arguments.prepend(QStringLiteral("fin=%1").arg(m_actuel.fin, 0, 'f', 3));
    for (int i = 0; i < m_actuel.interdits.size(); ++i) {
        const auto &c = m_actuel.interdits[i];
        QString pgm;
        if (c.suivi >= 0) {
            pgm = texteefface::cheminMasques(m_actuel.source, c);
        } else if (!c.pinceau.isNull()) {
            pgm = m_actuel.fichier + QStringLiteral(".pinceau%1.pgm").arg(i + 1);
            c.pinceau.convertToFormat(QImage::Format_Grayscale8).save(pgm, "PGM");
        }
        arguments.prepend(QStringLiteral("interdit=%1|%2|%3|%4")
                              .arg(QString::number(c.debut, 'f', 3), QString::number(c.fin, 'f', 3),
                                   texteefface::zonesTexte(c.zones), pgm));
    }
    // grand élément qui ne bouge pas : sur un plan fixe, le décor est inventé une seule fois (LaMa, affiné par Flux Fill si
    // le moteur IA l'a : ia_plaque.inc) ; pixane-ia vérifie que le plan convient, sinon la finition habituelle suit
    if (m_actuel.mode == 2 && m_actuel.suivi < 0 && m_actuel.interdits.isEmpty()
        && texteefface::grandElement(m_actuel.zones, m_actuel.pinceau)) {
        QStringList contour;
        if (m_actuel.pinceau.isNull() && modelesia::installes(modelesia::suivi()))
            contour << QStringLiteral("contour=%1|%2|%3").arg(modelesia::dossier(), QString::number((m_actuel.t0 + m_actuel.t1) / 2, 'f', 3),
                                                              m_actuel.fichier + QStringLiteral(".contour.masques"));
        if (!moteuria::affinagePossible()) {
            finition(arguments + QStringList{QStringLiteral("plaque=-")} + contour);
            return;
        }
        m_prepare = true;
        emit avance();
        const int generation = m_generation;
        moteuria::Moteur::instance().preparer(this, [this, arguments, contour, generation](const QString &flux) {
            if (generation != m_generation)
                return;
            m_prepare = false;
            finition(arguments + QStringList{QStringLiteral("plaque=") + (flux.isEmpty() ? QStringLiteral("-") : flux)} + contour);
        });
        return;
    }
    finition(arguments);
}

void FileTextes::finition(const QStringList &arguments)
{
    if (moteuria::finitionPossible()) {
        // finition par l'IA vidéo (moteur IA de la Suite, démarré au besoin) ; sans elle, comme avant
        m_prepare = true;
        emit avance();
        const int generation = m_generation;
        moteuria::Moteur::instance().preparerVideo(this, [this, arguments, generation](const QString &video) {
            if (generation != m_generation) // arrêté entre-temps : déjà tout remis à zéro
                return;
            m_prepare = false;
            lancer(video.isEmpty() ? arguments : arguments + QStringList{QStringLiteral("video=") + video});
        });
        return;
    }
    if (m_actuel.suivi >= 0 && moteuria::affinagePossible()) {
        // élément qui bouge : ce que LaMa invente est redessiné par Flux Fill (moteur IA de la Suite, démarré au besoin)
        m_prepare = true;
        emit avance();
        const int generation = m_generation;
        moteuria::Moteur::instance().preparer(this, [this, arguments, generation](const QString &affiner) {
            if (generation != m_generation) // arrêté entre-temps : déjà tout remis à zéro
                return;
            m_prepare = false;
            lancer(affiner.isEmpty() ? arguments : arguments + QStringList{QStringLiteral("affiner=") + affiner});
        });
        return;
    }
    lancer(arguments);
}

void FileTextes::controlerAncien(const texteefface::Travail &t)
{
    if (m_controles.contains(t.fichier) || QFile::exists(t.fichier + QStringLiteral(".controle")))
        return;
    m_controles.insert(t.fichier);
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    p->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
             QStringList{QStringLiteral("controle"), t.source, t.fichier} + t.avant);
}

void FileTextes::lancer(const QStringList &arguments)
{
    QFile::remove(m_actuel.fichier + QStringLiteral(".controle")); // ancien contrôle : refait à la fin du calcul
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
    ++m_generation;    // la préparation du moteur IA en cours (s'il y en a une) ne lancera rien
    m_prepare = false;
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
