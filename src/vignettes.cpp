#include "vignettes.h"

#include "dossiers.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QMetaObject>
#include <QPainter>

#include <Mlt.h>

#include <algorithm>
#include <cmath>
#include <memory>

QImage Vignettes::Bande::a(double t) const
{
    if (!valide())
        return {};
    const int i = pas <= 0 ? 0 : std::clamp(int(std::lround(t / pas)), 0, nombre() - 1);
    return image.copy(i * largeur, 0, largeur, image.height());
}

Vignettes &Vignettes::instance()
{
    static Vignettes *v = new Vignettes; // jamais détruit avant la fin (arrêté par arreter())
    return *v;
}

Vignettes::~Vignettes()
{
    arreter();
}

namespace {
// fichier du cache : <empreinte>-<pas en millisecondes>.jpg (le pas est dans le nom)
QString prefixe(const QString &chemin)
{
    return dossiers::travail(QStringLiteral("vignettes")) + QLatin1Char('/') + dossiers::empreinte(chemin);
}

bool lireCache(const QString &chemin, Vignettes::Bande &b)
{
    // nom : <empreinte>-<pas en millisecondes>-<largeur d'une vignette>.jpg
    const QFileInfo pre(prefixe(chemin));
    const QStringList l = pre.dir().entryList({pre.fileName() + QStringLiteral("-*-*.jpg")}, QDir::Files);
    if (l.isEmpty())
        return false;
    const QStringList morceaux = QFileInfo(l.first()).completeBaseName().split(QLatin1Char('-'));
    bool ok1 = false, ok2 = false;
    const int ms = morceaux.value(morceaux.size() - 2).toInt(&ok1);
    const int largeur = morceaux.value(morceaux.size() - 1).toInt(&ok2);
    QImage im(pre.dir().filePath(l.first()));
    if (!ok1 || !ok2 || largeur <= 0 || im.isNull())
        return false;
    b.image = im.convertToFormat(QImage::Format_RGB32);
    b.pas = ms / 1000.0;
    b.largeur = largeur;
    return b.valide();
}

void ecrireCache(const QString &chemin, const Vignettes::Bande &b)
{
    b.image.save(prefixe(chemin) + QLatin1Char('-') + QString::number(std::lround(b.pas * 1000)) + QLatin1Char('-')
                     + QString::number(b.largeur) + QStringLiteral(".jpg"),
                 "JPG", 80);
}
} // namespace

Vignettes::Bande Vignettes::bande(const QString &chemin, bool image)
{
    QMutexLocker garde(&m_verrou);
    auto it = m_bandes.constFind(chemin);
    if (it != m_bandes.cend())
        return *it;
    if (m_impossibles.contains(chemin) || m_file.contains(chemin))
        return {};
    Bande b;
    if (lireCache(chemin, b)) {
        m_bandes.insert(chemin, b);
        return b;
    }
    m_file << chemin;
    if (image)
        m_images.insert(chemin);
    if (!m_filActif) {
        if (m_fil.joinable())
            m_fil.join();
        m_filActif = true;
        m_arret = false;
        m_fil = std::thread([this] { travailler(); });
    }
    return {};
}

void Vignettes::oublier()
{
    QMutexLocker garde(&m_verrou);
    m_bandes.clear();
    m_impossibles.clear();
}

void Vignettes::arreter()
{
    {
        QMutexLocker garde(&m_verrou);
        m_file.clear();
    }
    m_arret = true;
    if (m_fil.joinable())
        m_fil.join();
    m_filActif = false;
}

void Vignettes::travailler()
{
    for (;;) {
        QString chemin;
        bool image = false;
        {
            QMutexLocker garde(&m_verrou);
            if (m_file.isEmpty() || m_arret) {
                m_filActif = false;
                return;
            }
            chemin = m_file.first();
            image = m_images.contains(chemin);
        }
        const Bande b = calculer(chemin, image, m_arret);
        if (m_arret)
            return;
        {
            QMutexLocker garde(&m_verrou);
            m_file.removeAll(chemin);
            m_images.remove(chemin);
            if (!b.valide()) {
                m_impossibles.insert(chemin);
                continue;
            }
            m_bandes.insert(chemin, b);
        }
        ecrireCache(chemin, b);
        QMetaObject::invokeMethod(this, [this, chemin] { emit pretes(chemin); }, Qt::QueuedConnection);
    }
}

Vignettes::Bande Vignettes::calculer(const QString &chemin, bool image, const std::atomic_bool &arret)
{
    Bande b;
    if (image) { // image fixe : lue directement, une seule vignette
        QImageReader r(chemin);
        r.setAutoTransform(true);
        const QSize t = r.size();
        if (t.isValid() && t.height() > 0)
            r.setScaledSize(QSize(std::max(1, int(std::lround(HAUTEUR * double(t.width()) / t.height()))), HAUTEUR));
        QImage im = r.read();
        if (im.isNull())
            return b;
        b.image = im.convertToFormat(QImage::Format_RGB32);
        b.largeur = b.image.width();
        b.pas = 0;
        return b;
    }
    // vidéo : une image par seconde (ou moins pour les longs fichiers), lue par MLT dans un petit format
    Mlt::Profile profil;
    profil.set_frame_rate(1, 1);
    Mlt::Producer p(profil, "avformat", chemin.toUtf8().constData());
    if (!p.is_valid() || p.get_int("video_index") < 0)
        return b;
    p.set("audio_index", -1);
    Mlt::Filter normal(profil, "pixane_hdr_normal"); // vidéo HDR : couleurs normales (ouverte sans les réglages de MLT)
    if (normal.is_valid())
        p.attach(normal);
    const int largeurSrc = p.get_int("meta.media.width"), hauteurSrc = p.get_int("meta.media.height");
    double rapport = hauteurSrc > 0 ? double(largeurSrc) / hauteurSrc : 16.0 / 9.0;
    const double aspect = p.get_double("meta.media.sample_aspect_num") / std::max(1.0, p.get_double("meta.media.sample_aspect_den"));
    if (aspect > 0.1)
        rapport *= aspect;
    rapport = std::clamp(rapport, 0.2, 5.0);
    const int lv = std::max(8, int(std::lround(HAUTEUR * rapport))) & ~1;
    profil.set_width(lv);
    profil.set_height(HAUTEUR);
    profil.set_sample_aspect(1, 1);
    profil.set_display_aspect(lv, HAUTEUR);
    profil.set_explicit(1);
    const int secondes = std::max(1, p.get_length());
    const int pas = std::max(1, int(std::ceil(double(secondes) / NOMBRE_MAX)));
    const int n = std::max(1, (secondes + pas - 1) / pas);
    QImage bande(lv * n, HAUTEUR, QImage::Format_RGB32);
    bande.fill(Qt::black);
    QPainter peintre(&bande);
    int faites = 0;
    for (int i = 0; i < n && !arret; ++i) {
        p.seek(i * pas);
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        if (!f)
            break;
        mlt_image_format format = mlt_image_rgba;
        int w = lv, h = HAUTEUR;
        const uint8_t *d = f->get_image(format, w, h);
        if (!d || w <= 0 || h <= 0)
            continue;
        const QImage im(d, w, h, QImage::Format_RGBA8888);
        peintre.drawImage(QRect(i * lv, 0, lv, HAUTEUR), im);
        ++faites;
    }
    peintre.end();
    if (arret || faites == 0)
        return b;
    b.image = bande;
    b.largeur = lv;
    b.pas = pas;
    return b;
}
