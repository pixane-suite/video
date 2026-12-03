// pixane-plugins.exe : plugins audio VST3 / CLAP, dans un processus à part (un plugin qui plante n'emporte pas Pixane
// Video).
//   pixane-plugins decrire <fichier>                                  effets du fichier, une ligne par effet :
//       « plugin \t genre \t chemin \t id \t nom \t éditeur \t catégorie »
//   pixane-plugins regler <genre> <chemin> <id> <fichier état> <titre> [<texte « pas de réglage »>] fenêtre de réglage
//       (celle du plugin, ou des curseurs) ; l'état (base64) est écrit dans le fichier à chaque changement et à la
//       fermeture. Les textes viennent de Pixane Video (déjà traduits).
#include "hote_son.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFile>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPointer>
#include <QSaveFile>
#include <QScreen>
#include <QScrollArea>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <cstdio>

#include <windows.h>

namespace {

class Fenetre : public QWidget
{
public:
    Fenetre(std::unique_ptr<hoteson::Instance> i, const QString &fichier, const QString &titre)
        : m_instance(std::move(i))
        , m_fichier(fichier)
    {
        setWindowTitle(titre);
        auto *v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 0, 0);
        m_sauver.setSingleShot(true);
        m_sauver.setInterval(300);
        connect(&m_sauver, &QTimer::timeout, this, [this] { sauver(); });
        m_instance->modifie = [this] { QMetaObject::invokeMethod(&m_sauver, qOverload<>(&QTimer::start), Qt::QueuedConnection); };
        if (m_instance->aFenetre()) {
            m_zone = new QWidget(this);
            m_zone->setAttribute(Qt::WA_NativeWindow);
            v->addWidget(m_zone);
            int l = 400, h = 300;
            m_instance->redimensionner = [this](int w, int ht) {
                QPointer<QWidget> z = m_zone;
                QMetaObject::invokeMethod(this, [this, z, w, ht] {
                    if (z)
                        taille(w, ht);
                }, Qt::QueuedConnection);
            };
            if (m_instance->ouvrirFenetre(reinterpret_cast<void *>(m_zone->winId()), l, h)) {
                taille(l, h);
            } else {
                delete m_zone;
                m_zone = nullptr;
            }
        }
        if (!m_zone)
            curseurs(v);
        connect(&m_tache, &QTimer::timeout, this, [this] { m_instance->tache(); });
        m_tache.start(30);
    }

protected:
    void closeEvent(QCloseEvent *e) override
    {
        m_tache.stop();
        m_instance->fermerFenetre();
        sauver();
        e->accept();
    }

private:
    void taille(int l, int h)
    {
        const qreal r = m_zone->devicePixelRatioF() > 0 ? m_zone->devicePixelRatioF() : 1.0;
        m_zone->setFixedSize(qRound(l / r), qRound(h / r));
        adjustSize();
    }

    // plugin sans fenêtre à lui : un curseur par réglage
    void curseurs(QVBoxLayout *v)
    {
        auto *defile = new QScrollArea(this);
        defile->setWidgetResizable(true);
        auto *page = new QWidget(defile);
        auto *f = new QFormLayout(page);
        const auto params = m_instance->parametres();
        if (params.empty())
            f->addRow(new QLabel(m_sansReglage, page));
        for (const hoteson::Parametre &p : params) {
            auto *ligne = new QWidget(page);
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            auto *s = new QSlider(Qt::Horizontal, ligne);
            const int crans = p.pas > 0 ? p.pas : 1000;
            s->setRange(0, crans);
            s->setValue(qRound(p.valeur * crans));
            auto *valeur = new QLabel(ligne);
            valeur->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("-000.00 dB__")));
            auto montrer = [this, valeur, id = p.id, unite = QString::fromStdString(p.unite)](double x) {
                QString t = QString::fromStdString(m_instance->texte(id, x)).trimmed();
                if (!unite.isEmpty() && !t.endsWith(unite))
                    t += QLatin1Char(' ') + unite;
                valeur->setText(t);
            };
            montrer(p.valeur);
            connect(s, &QSlider::valueChanged, this, [this, id = p.id, crans, montrer](int x) {
                const double n = double(x) / crans;
                m_instance->reglerParametre(id, n);
                montrer(n);
                m_sauver.start();
            });
            h->addWidget(s, 1);
            h->addWidget(valeur);
            f->addRow(QString::fromStdString(p.nom), ligne);
        }
        defile->setWidget(page);
        v->addWidget(defile);
        const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
        resize(m * 40, std::min(m * 40, m * 3 + int(params.size()) * m * 2 + m * 2));
    }

    void sauver()
    {
        m_instance->tache();
        QSaveFile s(m_fichier);
        if (s.open(QIODevice::WriteOnly)) {
            s.write(QByteArray::fromStdString(hoteson::base64(m_instance->etat())));
            s.commit();
        }
    }

    std::unique_ptr<hoteson::Instance> m_instance;
    QString m_fichier;
    QWidget *m_zone = nullptr;
    QString m_sansReglage = qApp->arguments().value(7, QStringLiteral("Ce plugin n'a pas de réglage."));
    QTimer m_sauver, m_tache;
};

} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const QStringList a = app.arguments();
    if (a.size() >= 3 && a[1] == QLatin1String("decrire")) {
        std::string err;
        const auto l = hoteson::decrire(a[2].toUtf8().toStdString(), &err);
        for (const auto &d : l)
            std::printf("plugin\t%s\t%s\t%s\t%s\t%s\t%s\n", d.genre.c_str(), d.chemin.c_str(), d.id.c_str(), d.nom.c_str(),
                        d.editeur.c_str(), d.categorie.c_str());
        if (l.empty())
            std::printf("erreur\t%s\n", err.c_str());
        std::fflush(stdout);
        return 0;
    }
    if (a.size() >= 7 && a[1] == QLatin1String("regler")) {
        std::string err;
        auto i = hoteson::Instance::creer(a[2].toStdString(), a[3].toUtf8().toStdString(), a[4].toStdString(), 48000, 2,
                                          4096, &err);
        if (!i) {
            std::printf("erreur\t%s\n", err.c_str());
            return 2;
        }
        QFile f(a[5]);
        if (f.open(QIODevice::ReadOnly))
            i->chargerEtat(hoteson::debase64(f.readAll().toStdString()));
        app.setWindowIcon(QIcon(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-video.ico")));
        Fenetre w(std::move(i), a[5], a[6]);
        w.show();
        w.raise();
        w.activateWindow();
        if (const QString capture = qEnvironmentVariable("PIXANE_CAPTURE"); !capture.isEmpty()) // essais : image de l'écran
            QTimer::singleShot(2500, &w, [&w, capture] {
                // PrintWindow : aussi le dessin du plugin (fenêtre Windows à lui), même écran éteint
                const HWND h = reinterpret_cast<HWND>(w.winId());
                RECT r{};
                GetClientRect(h, &r);
                QImage image(r.right, r.bottom, QImage::Format_ARGB32);
                HDC ecran = GetDC(nullptr), dc = CreateCompatibleDC(ecran);
                HBITMAP b = CreateCompatibleBitmap(ecran, r.right, r.bottom);
                SelectObject(dc, b);
                PrintWindow(h, dc, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
                BITMAPINFO bi{};
                bi.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB};
                GetDIBits(dc, b, 0, UINT(r.bottom), image.bits(), &bi, DIB_RGB_COLORS);
                DeleteObject(b);
                DeleteDC(dc);
                ReleaseDC(nullptr, ecran);
                image.convertToFormat(QImage::Format_RGB32).save(capture);
                w.close();
            });
        return app.exec();
    }
    std::printf("usage : pixane-plugins decrire <fichier> | regler <genre> <chemin> <id> <etat> <titre>\n");
    return 1;
}
