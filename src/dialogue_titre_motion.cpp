#include "dialogue_titre_motion.h"

#include "dialogue_bandeau.h"
#include "editeur_titre.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using namespace projets_motion;

namespace {
constexpr double IPS_APERCU = 25; // images montrées par seconde
}

DialogueTitreMotion::DialogueTitreMotion(const QString &pixmot, const Choix &choix, bool ajout, QWidget *parent)
    : QDialog(parent)
    , m_pixmot(pixmot)
    , m_reglables(reglables(pixmot))
{
    setWindowTitle(QFileInfo(pixmot).completeBaseName());
    m_attente.setSingleShot(true);
    m_attente.setInterval(450);
    connect(&m_attente, &QTimer::timeout, this, [this] { calculer(false); });
    m_lecture.setInterval(int(1000 / IPS_APERCU));
    m_lecture.setTimerType(Qt::PreciseTimer);
    connect(&m_lecture, &QTimer::timeout, this, [this] { // une machine lente saute des images
        const double duree = m_duree->value();
        const int n = int(m_images.size());
        const int i = n ? int(m_depuis.elapsed() / 1000.0 / duree * n) : 0;
        if (i >= n) {
            m_lecture.stop();
            dessiner(m_fixe);
        } else {
            dessiner(m_images[i]);
        }
    });
    construire(choix, ajout);
    calculer(false);
}

DialogueTitreMotion::~DialogueTitreMotion()
{
    if (m_calcul) {
        m_calcul->disconnect(this);
        m_calcul->kill();
        m_calcul->waitForFinished(2000);
    }
}

void DialogueTitreMotion::construire(const Choix &choix, bool ajout)
{
    auto *v = new QVBoxLayout(this);
    const int em = fontMetrics().horizontalAdvance(QLatin1Char('M')), ligne = fontMetrics().lineSpacing();
    m_apercu = new QLabel(this);
    m_apercu->setAlignment(Qt::AlignCenter);
    m_apercu->setFixedSize(em * 44, em * 14);
    m_apercu->setToolTip(tr("Cliquer pour revoir l'animation"));
    m_apercu->setCursor(Qt::PointingHandCursor);
    m_apercu->installEventFilter(this);
    v->addWidget(m_apercu, 0, Qt::AlignHCenter);

    auto *defile = new QScrollArea(this); // un modèle peut publier beaucoup de valeurs
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    auto *page = new QWidget;
    auto *vp = new QVBoxLayout(page);
    vp->setContentsMargins(0, 0, 0, 0);
    auto *textes = new QFormLayout;
    auto *options = new QFormLayout;
    for (auto *f : {textes, options})
        f->setVerticalSpacing(8);
    QLineEdit *premier = nullptr;
    QWidget *couleurs = nullptr;
    QGridLayout *grille = nullptr;
    int nCouleurs = 0;
    for (const QJsonValue &pv : m_reglables.publiees) {
        const QJsonObject po = pv.toObject();
        const QString nom = po["nom"].toString(), chemin = po["chemin"].toString();
        if (m_valeurs.contains(nom)) // même nom sur plusieurs calques : un seul réglage pour tous
            continue;
        const QJsonValue valeur = choix.reglages.contains(nom) ? choix.reglages[nom] : po["valeur"];
        m_valeurs[nom] = valeur;
        switch (genre(chemin)) {
        case Genre::Texte: {
            auto *e = new QLineEdit(valeur.toString().replace(QLatin1Char('\n'), QStringLiteral("\\n")), this);
            e->setClearButtonEnabled(true);
            textes->addRow(nom, e);
            premier = premier ? premier : e;
            connect(e, &QLineEdit::textChanged, this,
                    [this, nom](QString s) { regler(nom, s.replace(QStringLiteral("\\n"), QStringLiteral("\n"))); });
            break;
        }
        case Genre::Image: {
            auto *rangee = new QWidget(this);
            auto *l = new QHBoxLayout(rangee);
            l->setContentsMargins(0, 0, 0, 0);
            l->setSpacing(8);
            auto *choisir = new QPushButton(tr("Choisir…"), rangee), *enlever = new QPushButton(tr("Enlever"), rangee);
            choisir->setToolTip(tr("PNG, SVG, JPEG, WebP, AI ou PDF. L'image prend la place de celle du modèle, sans être "
                                   "déformée."));
            enlever->setEnabled(!valeur.toString().isEmpty());
            l->addWidget(choisir);
            l->addWidget(enlever);
            l->addStretch();
            options->addRow(nom, rangee);
            connect(choisir, &QPushButton::clicked, this, [this, nom, enlever] {
                if (const QByteArray o = logo::choisir(this); !o.isEmpty()) {
                    enlever->setEnabled(true);
                    regler(nom, QStringLiteral("data:image/png;base64,") + QString::fromLatin1(o.toBase64()));
                }
            });
            connect(enlever, &QPushButton::clicked, this, [this, nom, enlever] {
                enlever->setEnabled(false);
                regler(nom, QString());
            });
            break;
        }
        case Genre::Police: {
            auto *q = new QFontComboBox(this);
            q->setCurrentFont(QFont(valeur.toString()));
            options->addRow(nom, q);
            connect(q, &QFontComboBox::currentFontChanged, this, [this, nom](const QFont &f) { regler(nom, f.family()); });
            break;
        }
        case Genre::Couleur: {
            if (!couleurs) { // ensemble, sur deux colonnes
                couleurs = new QWidget(this);
                grille = new QGridLayout(couleurs);
                grille->setContentsMargins(0, 0, 0, 0);
                grille->setHorizontalSpacing(8);
                grille->setVerticalSpacing(6);
                grille->setColumnStretch(1, 1);
                grille->setColumnStretch(3, 1);
            }
            auto *b = new QPushButton(couleurs);
            b->setFixedSize(ligne * 2 + 12, ligne + 12);
            b->setToolTip(tr("Choisir la couleur"));
            EditeurTitre::peindreBouton(b, QColor(valeur.toString()));
            auto *n = new QLabel(nom, couleurs);
            n->setWordWrap(true);
            grille->addWidget(b, nCouleurs / 2, (nCouleurs % 2) * 2);
            grille->addWidget(n, nCouleurs / 2, (nCouleurs % 2) * 2 + 1);
            ++nCouleurs;
            connect(b, &QPushButton::clicked, this, [this, nom, b] {
                const QColor c = QColorDialog::getColor(QColor(m_valeurs[nom].toString()), this, tr("Choisir la couleur"));
                if (!c.isValid())
                    return;
                EditeurTitre::peindreBouton(b, c);
                regler(nom, c.name());
            });
            break;
        }
        case Genre::Nombres: {
            auto *rangee = new QWidget(this);
            auto *l = new QHBoxLayout(rangee);
            l->setContentsMargins(0, 0, 0, 0);
            const QJsonArray a = valeur.toArray();
            // taille en largeur et en hauteur identiques : une seule case
            const bool liees = chemin == QLatin1String("echelle") && a.size() == 2 && a[0] == a[1];
            for (int i = 0; i < (liees ? 1 : a.size()); ++i) {
                auto *s = new QDoubleSpinBox(rangee);
                s->setRange(-1e7, 1e7);
                s->setDecimals(2);
                s->setValue(a[i].toDouble());
                l->addWidget(s, 1);
                connect(s, &QDoubleSpinBox::valueChanged, this, [this, nom, i, liees](double x) {
                    QJsonArray t = m_valeurs[nom].toArray();
                    if (i < t.size())
                        t[i] = x;
                    if (liees && t.size() == 2)
                        t[1] = x;
                    regler(nom, t);
                });
            }
            options->addRow(nom, rangee);
            break;
        }
        }
    }
    if (couleurs)
        options->addRow(tr("Couleurs"), couleurs);
    m_duree = new QDoubleSpinBox(this);
    m_duree->setRange(0.1, 3600);
    m_duree->setDecimals(2);
    m_duree->setSingleStep(0.1); // flèches et molette : 0,5 s possible sans taper le nombre
    m_duree->setAccelerated(true);
    m_duree->setSuffix(tr(" s"));
    m_duree->setValue(choix.duree > 0 ? choix.duree : m_reglables.duree);
    m_duree->setToolTip(m_reglables.protege_debut > 0 || m_reglables.protege_fin > 0
                            ? tr("Le début (%1 s) et la fin (%2 s) gardent leur vitesse : seul le milieu s'étire")
                                  .arg(m_reglables.protege_debut).arg(m_reglables.protege_fin)
                            : tr("Plus longue : la composition reste sur sa dernière image ; plus courte : elle est coupée"));
    options->addRow(tr("Durée"), m_duree);
    connect(m_duree, &QDoubleSpinBox::valueChanged, this, &DialogueTitreMotion::demander);

    if (m_reglables.publiees.isEmpty()) {
        auto *l = new QLabel(tr("Ce projet ne publie aucune valeur. Dans Pixane Motion, bouton « Publier une valeur » "
                                "d'un calque pour rendre son texte, sa couleur ou une autre valeur réglable ici."), page);
        l->setWordWrap(true);
        vp->addWidget(l);
    }
    vp->addLayout(textes);
    vp->addSpacing(ligne / 2);
    auto *section = new QLabel(tr("OPTIONS (gardées pour la prochaine fois)"), page);
    section->setObjectName("titre_section");
    vp->addWidget(section);
    vp->addLayout(options);
    vp->addStretch();
    defile->setWidget(page);
    defile->setMinimumHeight(std::min(page->sizeHint().height() + 4, ligne * 26));
    v->addWidget(defile, 1);

    auto *boutons = new QDialogButtonBox(this);
    auto *ok = boutons->addButton(ajout ? tr("Ajouter") : tr("Appliquer"), QDialogButtonBox::AcceptRole);
    ok->setDefault(true);
    ok->setMinimumWidth(em * 9);
    if (!ajout) {
        auto *origine = boutons->addButton(tr("Valeurs d'origine"), QDialogButtonBox::ResetRole);
        connect(origine, &QPushButton::clicked, this, [this] {
            for (const QJsonValue &pv : m_reglables.publiees)
                m_valeurs[pv.toObject()["nom"].toString()] = pv.toObject()["valeur"];
            m_duree->setValue(m_reglables.duree);
            accept();
        });
    }
    boutons->addButton(tr("Annuler"), QDialogButtonBox::RejectRole);
    v->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::accepted, this, &DialogueTitreMotion::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &DialogueTitreMotion::reject);
    if (premier)
        premier->setFocus();
    dessiner({});
}

Choix DialogueTitreMotion::choix() const
{
    Choix c;
    QStringList vus;
    for (const QJsonValue &pv : m_reglables.publiees) {
        const QJsonObject po = pv.toObject();
        const QString nom = po["nom"].toString();
        if (vus.contains(nom)) // la première valeur de ce nom fait référence
            continue;
        vus << nom;
        if (m_valeurs[nom] != po["valeur"])
            c.reglages[nom] = m_valeurs[nom];
    }
    if (std::abs(m_duree->value() - m_reglables.duree) > 0.006)
        c.duree = m_duree->value();
    return c;
}

void DialogueTitreMotion::accept()
{
    garderOptions(m_pixmot, choix());
    QDialog::accept();
}

void DialogueTitreMotion::done(int resultat)
{
    // le calcul de l'aperçu ne doit pas ralentir celui du titre, lancé juste après
    m_attente.stop();
    m_lecture.stop();
    if (m_calcul) {
        m_calcul->disconnect(this);
        m_calcul->kill();
        m_calcul->deleteLater();
        m_calcul = nullptr;
    }
    QDialog::done(resultat);
}

void DialogueTitreMotion::regler(const QString &nom, const QJsonValue &v)
{
    m_valeurs[nom] = v;
    demander();
}

void DialogueTitreMotion::demander()
{
    m_attente.start();
}

void DialogueTitreMotion::calculer(bool animation)
{
    const QString motion = dossierMotion();
    if (m_calcul) { // dépassé
        m_calcul->disconnect(this);
        m_calcul->kill();
        m_calcul->deleteLater();
        m_calcul = nullptr;
    }
    if (motion.isEmpty() || !m_dossier.isValid()) {
        m_apercu->setText(tr("Installez Pixane Motion pour voir l'aperçu et poser ce titre."));
        return;
    }
    if (!animation) {
        m_lecture.stop();
        m_images.clear();
        ++m_numero;
    }
    const QString base = QStringLiteral("%1-%2").arg(m_numero).arg(animation ? 'a' : 'f');
    const QString d = m_dossier.filePath(base);
    QDir().mkpath(d);
    const Choix c = choix();
    const double duree = m_duree->value(), milieu = duree / 2;
    QJsonObject o{{"format", "seq_png"}, {"fichier", QDir::toNativeSeparators(QDir(d).filePath(QStringLiteral("i.png")))},
                  {"alpha", true}, {"son", false}, {"rapide", true}, {"reglages", c.reglages}, {"duree", c.duree},
                  {"echelle", std::clamp(m_apercu->width() * devicePixelRatioF() * 1.25 / std::max(1, m_reglables.largeur), 0.05, 1.0)}};
    if (!animation) {
        o["debut"] = milieu;
        o["fin"] = milieu + 0.5 / std::max(1.0, m_reglables.ips);
    }
    const QString reglages = QDir(d).filePath(QStringLiteral("reglages.json"));
    QFile f(reglages);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(o).toJson());
    f.close();
    m_calcul = new QProcess(this);
    m_calcul->setStandardOutputFile(QProcess::nullDevice());
    m_calcul->setStandardErrorFile(QProcess::nullDevice());
    m_calcul->setWorkingDirectory(motion);
    connect(m_calcul, &QProcess::finished, this, [this, animation, d] {
        m_calcul->deleteLater();
        m_calcul = nullptr;
        QVector<QImage> l;
        for (const QFileInfo &i : QDir(d).entryInfoList({QStringLiteral("*.png")}, QDir::Files, QDir::Name))
            l << QImage(i.absoluteFilePath());
        QDir(d).removeRecursively();
        if (l.isEmpty()) {
            if (!animation)
                m_apercu->setText(tr("Aperçu impossible."));
            return;
        }
        if (!animation) {
            m_fixe = l[l.size() / 2];
            m_zone = {};
        }
        // la partie de l'image où le titre se trouve, avec un peu d'air, aux proportions de l'aperçu
        QRect utile;
        for (const QImage &brute : animation ? l : QVector<QImage>{m_fixe}) {
            const QImage im = brute.convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < im.height(); y += 3) {
                const QRgb *p = reinterpret_cast<const QRgb *>(im.constScanLine(y));
                for (int x = 0; x < im.width(); x += 3)
                    if (qAlpha(p[x]) > 40)
                        utile |= QRect(x, y, 3, 3);
            }
        }
        const double w = m_fixe.width(), h = m_fixe.height(), rapport = double(m_apercu->width()) / m_apercu->height();
        if (!utile.isEmpty() && w > 0 && h > 0) {
            QRectF z = QRectF(utile).adjusted(-w * 0.04, -h * 0.05, w * 0.04, h * 0.05);
            double l1 = std::max({z.width(), z.height() * rapport, w * 0.4}), h1 = l1 / rapport;
            if (h1 > h) {
                h1 = h;
                l1 = h * rapport;
            }
            z = QRectF(z.center() - QPointF(l1 / 2, h1 / 2), QSizeF(l1, h1));
            z.moveTop(std::clamp(z.top(), 0.0, h - h1));
            z.moveLeft(l1 <= w ? std::clamp(z.left(), 0.0, w - l1) : (w - l1) / 2);
            m_zone = QRectF(z.x() / w, z.y() / h, z.width() / w, z.height() / h);
        }
        if (animation) {
            m_images = l;
            jouer();
        } else {
            dessiner(m_fixe);
            calculer(true);
        }
    });
    connect(m_calcul, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            m_apercu->setText(tr("Aperçu impossible."));
    });
    m_calcul->start(QDir(motion).filePath(QStringLiteral("pixane-motion-export.exe")),
                    {QDir::toNativeSeparators(m_pixmot), QDir::toNativeSeparators(reglages)});
}

void DialogueTitreMotion::jouer()
{
    if (m_images.isEmpty() || !qEnvironmentVariableIsEmpty("PIXANE_CAPTURE")) { // captures : toujours la même image
        dessiner(m_fixe);
        return;
    }
    m_depuis.start();
    m_lecture.start();
}

bool DialogueTitreMotion::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_apercu && e->type() == QEvent::MouseButtonPress)
        jouer();
    return QDialog::eventFilter(o, e);
}

void DialogueTitreMotion::dessiner(const QImage &image)
{
    const double dpr = devicePixelRatioF();
    QPixmap pm(m_apercu->size() * dpr);
    QLinearGradient g(0, 0, pm.width(), pm.height());
    g.setColorAt(0, QColor(0x4a, 0x51, 0x60));
    g.setColorAt(1, QColor(0x2a, 0x2e, 0x38));
    QPainter p(&pm);
    p.fillRect(pm.rect(), g);
    if (image.isNull()) {
        p.setPen(Qt::white);
        QFont f = font();
        f.setPixelSize(int(fontMetrics().height() * dpr * 0.8));
        p.setFont(f);
        p.drawText(pm.rect(), Qt::AlignCenter, tr("Pixane Motion prépare l'aperçu…"));
    } else {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF z = m_zone.isEmpty() ? QRectF(0, 0, 1, 1) : m_zone;
        const double k = pm.width() / (z.width() * image.width());
        p.drawImage(QRectF(-z.x() * image.width() * k, -z.y() * image.height() * k, image.width() * k, image.height() * k), image);
    }
    p.end();
    pm.setDevicePixelRatio(dpr);
    m_apercu->setPixmap(pm);
}
