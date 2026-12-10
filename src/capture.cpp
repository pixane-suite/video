#include "capture.h"

#include <QSettings>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QGuiApplication>
#include <QTimer>
#include <QVBoxLayout>

#include <windows.h>

namespace capture {

namespace {

QString programme()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-capture.exe");
}

} // namespace

Appareils lister()
{
    auto tr = [](const char *t) { return QCoreApplication::translate("capture", t); };
    Appareils a;
    QProcess p;
    p.start(programme(), {QStringLiteral("lister")});
    if (!p.waitForFinished(15000)) {
        p.kill();
        a.erreur = tr("Le programme de capture (pixane-capture.exe) ne répond pas.");
        return a;
    }
    QVector<QRect> autres;
    for (const QByteArray &brut : p.readAllStandardOutput().split('\n')) {
        const QString l = QString::fromUtf8(brut).trimmed();
        if (l.startsWith(QLatin1String("ecran "))) {
            const QStringList v = l.split(QLatin1Char(' '));
            if (v.size() >= 6) {
                const QRect r(v[1].toInt(), v[2].toInt(), v[3].toInt(), v[4].toInt());
                (v[5] == QLatin1String("1") ? a.ecrans : autres) << r;
            }
        } else if (l.startsWith(QLatin1String("video "))) {
            a.cameras << l.mid(6);
        } else if (l.startsWith(QLatin1String("audio "))) {
            a.micros << l.mid(6);
        }
    }
    a.ecrans += autres;
    return a;
}

} // namespace capture

DialogueCapture::DialogueCapture(const capture::Appareils &a, QWidget *parent)
    : QDialog(parent)
    , m_appareils(a)
{
    setWindowTitle(tr("Capturer l'écran ou la webcam"));
    auto *v = new QVBoxLayout(this);
    auto *f = new QFormLayout;
    m_ecran = new QComboBox(this);
    m_ecran->addItem(tr("Aucun"));
    for (int i = 0; i < a.ecrans.size(); ++i)
        m_ecran->addItem((i == 0 ? tr("Écran principal — %1 × %2") : tr("Écran %3 — %1 × %2"))
                             .arg(a.ecrans[i].width()).arg(a.ecrans[i].height()).arg(i + 1));
    m_ecran->setCurrentIndex(a.ecrans.isEmpty() ? 0 : 1);
    f->addRow(tr("Écran"), m_ecran);
    m_ips = new QComboBox(this);
    m_ips->addItem(tr("30 images par seconde"), 30);
    m_ips->addItem(tr("60 images par seconde (jeux, mouvements rapides)"), 60);
    f->addRow(tr("Fluidité"), m_ips);
    m_souris = new QCheckBox(tr("Montrer la souris"), this);
    m_souris->setChecked(true);
    f->addRow(QString(), m_souris);
    m_zoom = new QCheckBox(tr("Zoom qui suit la souris à chaque clic (tutoriels)"), this);
    m_zoom->setToolTip(tr("L'image s'agrandit en douceur un peu avant chaque clic, suit la souris, puis revient à "
                          "l'écran entier. Ce sont des images clés du clip : à retirer ou à changer ensuite."));
    m_zoom->setChecked(QSettings().value(QStringLiteral("capture/zoom_souris"), true).toBool());
    f->addRow(QString(), m_zoom);
    m_camera = new QComboBox(this);
    m_camera->addItem(tr("Aucune"));
    m_camera->addItems(a.cameras);
    f->addRow(tr("Webcam"), m_camera);
    m_micro = new QComboBox(this);
    m_micro->addItem(tr("Aucun"));
    m_micro->addItems(a.micros);
    m_micro->setCurrentIndex(a.micros.isEmpty() ? 0 : 1);
    f->addRow(tr("Micro"), m_micro);
    v->addLayout(f);
    m_decompte = new QCheckBox(tr("Décompte de 3 secondes avant de commencer"), this);
    m_decompte->setChecked(true);
    v->addWidget(m_decompte);
    m_cacher = new QCheckBox(tr("Réduire Pixane Video pendant la capture de l'écran"), this);
    m_cacher->setChecked(true);
    v->addWidget(m_cacher);
    auto *note = new QLabel(tr("Une petite barre « Arrêter » reste devant pendant l'enregistrement (elle n'apparaît pas "
                               "dans la vidéo). L'écran et la webcam sont posés à la tête de lecture : la webcam en "
                               "petit, dans le coin, sur la piste du dessus."),
                            this);
    note->setWordWrap(true);
    note->setObjectName("discret");
    v->addWidget(note);
    if (!a.erreur.isEmpty()) {
        auto *e = new QLabel(a.erreur, this);
        e->setWordWrap(true);
        v->addWidget(e);
    }
    auto *b = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    auto *go = b->addButton(tr("●  Enregistrer"), QDialogButtonBox::AcceptRole);
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto maj = [this, go] {
        go->setEnabled(m_ecran->currentIndex() > 0 || m_camera->currentIndex() > 0);
        m_ips->setEnabled(m_ecran->currentIndex() > 0);
        m_souris->setEnabled(m_ecran->currentIndex() > 0);
        m_zoom->setEnabled(m_ecran->currentIndex() > 0);
        m_cacher->setEnabled(m_ecran->currentIndex() > 0);
    };
    connect(m_ecran, &QComboBox::currentIndexChanged, this, maj);
    connect(m_camera, &QComboBox::currentIndexChanged, this, maj);
    maj();
    v->addWidget(b);
    resize(fontMetrics().averageCharWidth() * 75, sizeHint().height());
}

capture::Choix DialogueCapture::choix() const
{
    capture::Choix c;
    if (m_ecran->currentIndex() > 0)
        c.ecran = m_appareils.ecrans.value(m_ecran->currentIndex() - 1);
    c.ips = m_ips->currentData().toInt();
    c.souris = m_souris->isChecked();
    c.zoomSouris = m_zoom->isChecked();
    QSettings().setValue(QStringLiteral("capture/zoom_souris"), c.zoomSouris);
    if (m_camera->currentIndex() > 0)
        c.camera = m_camera->currentText();
    if (m_micro->currentIndex() > 0)
        c.micro = m_micro->currentText();
    c.decompte = m_decompte->isChecked();
    c.cacher = m_cacher->isChecked();
    return c;
}

// ---------------------------------------------------------------------------------------------------------------

BarreCapture::BarreCapture(const capture::Choix &c, const QString &dossier, QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::WindowStaysOnTopHint | Qt::FramelessWindowHint)
    , m_choix(c)
    , m_dossier(dossier)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Capture"));
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(10, 6, 6, 6);
    m_temps = new QLabel(this);
    m_temps->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("● 00:00:00 ")));
    h->addWidget(m_temps);
    auto *stop = new QPushButton(tr("■  Arrêter"), this);
    h->addWidget(stop);
    connect(stop, &QPushButton::clicked, this, &BarreCapture::arreter);
    setStyleSheet(QStringLiteral("BarreCapture { border: 2px solid #e5484d; border-radius: 6px; }"));
    m_horloge = new QTimer(this);
    m_horloge->setInterval(250);
    connect(m_horloge, &QTimer::timeout, this, [this] {
        if (m_decompte > 0) {
            m_temps->setText(tr("Début dans %1…").arg((m_decompte + 3) / 4));
            if (--m_decompte == 0)
                lancer();
            return;
        }
        const qint64 s = m_depuis.isValid() ? m_depuis.elapsed() / 1000 : 0;
        m_temps->setText(QStringLiteral("<span style='color:#e5484d'>●</span> %1:%2:%3")
                             .arg(s / 3600, 2, 10, QLatin1Char('0'))
                             .arg(s / 60 % 60, 2, 10, QLatin1Char('0'))
                             .arg(s % 60, 2, 10, QLatin1Char('0')));
    });
}

BarreCapture::~BarreCapture()
{
    for (QProcess *p : std::as_const(m_processus))
        if (p->state() != QProcess::NotRunning) {
            p->write("q\n");
            p->closeWriteChannel();
            if (!p->waitForFinished(5000))
                p->kill();
        }
}

void BarreCapture::demarrer()
{
    // en haut au milieu de l'écran filmé (ou de l'écran principal)
    adjustSize();
    QRect ecran = QGuiApplication::primaryScreen()->geometry();
    for (QScreen *s : QGuiApplication::screens()) { // l'écran Qt qui correspond à celui choisi (pixels réels)
        const QRect g = s->geometry();
        const double k = s->devicePixelRatio();
        const QRect &c = m_choix.ecran;
        if (!c.isEmpty() && qRound(g.width() * k) == c.width() && qRound(g.height() * k) == c.height()
            && (g.x() < 0) == (c.x() < 0) && (g.x() == 0) == (c.x() == 0))
            ecran = g;
    }
    move(ecran.center().x() - width() / 2, ecran.top() + 8);
    show();
    // invisible dans la capture de l'écran
    SetWindowDisplayAffinity(reinterpret_cast<HWND>(winId()), 0x00000011 /* WDA_EXCLUDEFROMCAPTURE */);
    m_decompte = m_choix.decompte ? 12 : 0;
    m_horloge->start();
    if (!m_decompte)
        lancer();
}

void BarreCapture::lancer()
{
    QDir().mkpath(m_dossier);
    const QString base = QDir(m_dossier).filePath(
        tr("Capture %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss"))));
    auto demarrer = [this](const QStringList &arguments) {
        auto *p = new QProcess(this);
        p->setProgram(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-capture.exe"));
        p->setArguments(arguments);
        connect(p, &QProcess::readyReadStandardOutput, this, [this, p] {
            while (p->canReadLine()) {
                const QByteArray l = p->readLine().trimmed();
                if (l.startsWith("erreur") && m_erreur.isEmpty()) {
                    if (l.contains("micro"))
                        m_erreur = tr("Le micro ne s'ouvre pas. Vérifiez dans Windows : Paramètres > Confidentialité et "
                                      "sécurité > Microphone (« Accès au microphone » et « Autoriser les applications de "
                                      "bureau » doivent être activés).");
                    else if (l.contains("webcam"))
                        m_erreur = tr("La webcam ne s'ouvre pas. Vérifiez dans Windows : Paramètres > Confidentialité "
                                      "et sécurité > Caméra ; et qu'aucun autre logiciel ne l'utilise.");
                    else if (l.contains("ecran"))
                        m_erreur = tr("L'écran ne peut pas être enregistré (session Windows verrouillée, écran en veille "
                                      "ou zone hors de l'écran).");
                    else
                        m_erreur = tr("La capture s'est arrêtée (%1).").arg(QString::fromUtf8(l));
                }
            }
        });
        connect(p, &QProcess::finished, this, [this] { termine(); });
        m_processus << p;
        p->start();
    };
    // le micro va avec l'écran (ou avec la webcam s'il n'y a pas d'écran)
    if (!m_choix.ecran.isEmpty()) {
        m_fichierEcran = base + tr(" écran.mkv");
        QStringList a{QStringLiteral("enregistrer"), m_fichierEcran, QStringLiteral("ecran"),
                      QString::number(m_choix.ecran.x()), QString::number(m_choix.ecran.y()),
                      QString::number(m_choix.ecran.width()), QString::number(m_choix.ecran.height()),
                      QString::number(m_choix.ips), m_choix.souris ? QStringLiteral("1") : QStringLiteral("0")};
        if (!m_choix.micro.isEmpty())
            a << QStringLiteral("audio") << m_choix.micro;
        demarrer(a);
    }
    if (!m_choix.camera.isEmpty()) {
        m_fichierCamera = base + tr(" webcam.mkv");
        QStringList a{QStringLiteral("enregistrer"), m_fichierCamera, QStringLiteral("webcam"), m_choix.camera};
        if (!m_choix.micro.isEmpty() && m_choix.ecran.isEmpty())
            a << QStringLiteral("audio") << m_choix.micro;
        demarrer(a);
    }
    m_depuis.start();
}

void BarreCapture::arreter()
{
    if (m_arret)
        return;
    m_arret = true;
    if (m_decompte > 0 || m_processus.isEmpty()) { // arrêté pendant le décompte : rien d'enregistré
        m_decompte = 0;
        m_fichierEcran.clear();
        m_fichierCamera.clear();
        emit fini(QString(), QString(), QString());
        close();
        return;
    }
    m_temps->setText(tr("Fin de l'enregistrement…"));
    for (QProcess *p : std::as_const(m_processus))
        if (p->state() != QProcess::NotRunning) {
            p->write("q\n");
            p->closeWriteChannel();
        }
}

void BarreCapture::termine()
{
    for (QProcess *p : std::as_const(m_processus))
        if (p->state() != QProcess::NotRunning) {
            if (!m_arret && !m_erreur.isEmpty()) // une source s'est arrêtée seule : tout arrêter
                arreter();
            return;
        }
    m_horloge->stop();
    auto existe = [](const QString &f) { return !f.isEmpty() && QFile(f).size() > 1000 ? f : QString(); };
    emit fini(existe(m_fichierEcran), existe(m_fichierCamera), m_erreur);
    close();
}
