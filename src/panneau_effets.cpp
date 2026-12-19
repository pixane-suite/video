#include "panneau_effets.h"

#include "effets_image.h"
#include "effets_noms.h"
#include "image_calcul.h"
#include "transitions.h"
#include "vignettes_panneaux.h"

#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

namespace {

constexpr QSize APERCU = vignettes_panneaux::TAILLE;

class ListeEffets : public QListWidget
{
public:
    using QListWidget::QListWidget;

protected:
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override
    {
        auto *m = new QMimeData;
        if (!items.isEmpty())
            m->setData(PanneauEffets::TYPE_MIME, items.first()->data(Qt::UserRole).toString().toUtf8());
        return m;
    }
};

// onde de son, différente pour chaque effet
QImage onde(int n, QColor couleur)
{
    const QSize t = APERCU * 2;
    QImage im(t, QImage::Format_RGBA8888);
    im.fill(QColor(28, 30, 38));
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(couleur, 4));
    QPainterPath chemin;
    const double h = t.height() / 2.0;
    for (int x = 12; x < t.width() - 12; ++x) {
        const double u = x / double(t.width());
        const double y = h + std::sin(u * (10 + n % 5 * 4) + n) * h * (0.25 + 0.5 * std::abs(std::sin(u * 3.1 + n)));
        if (x == 12)
            chemin.moveTo(x, y);
        else
            chemin.lineTo(x, y);
    }
    p.drawPath(chemin);
    p.end();
    return im;
}

// fondu d'un clip à un niveau donné (1 : image entière, 0 : fin du fondu), comme le filtre pixane_fondu
QImage fondre(const QImage &base, const QString &genre, const std::function<double(double)> &niveauA)
{
    QImage im = base.copy();
    const bool flou = genre == QLatin1String("flou"), film = genre == QLatin1String("film");
    const bool transparent = genre == QLatin1String("transparent");
    const double blanc = genre == QLatin1String("blanc") ? 255 : 0;
    std::vector<QImage> flous; // images de plus en plus floues
    if (flou)
        for (int i = 0; i <= 6; ++i) {
            QImage f = base.copy();
            const double t = i / 6.0;
            image::flou(f.bits(), f.width(), f.height(), std::lround(t * t * f.height() / 10.0) * 1.7);
            flous.push_back(f);
        }
    for (int x = 0; x < im.width(); ++x) {
        const double niveau = std::clamp(niveauA((x + 0.5) / im.width()), 0.0, 1.0), t = 1 - niveau;
        const double m = t * t * (3 - 2 * t), g = std::pow(niveau, 0.8);
        const QImage &source = flou ? flous[size_t(std::lround(t * 6))] : base;
        for (int y = 0; y < im.height(); ++y) {
            const uchar *e = source.constScanLine(y) + x * 4;
            uchar *o = im.scanLine(y) + x * 4;
            const double damier = ((x / 12) + (y / 12)) % 2 ? 115 : 77;
            for (int c = 0; c < 3; ++c) {
                constexpr double teinte[3] = {230, 108, 27}, chaud[3] = {255, 236, 205};
                double v = e[c] * niveau + (transparent ? damier : blanc) * t;
                if (film)
                    v = std::min(255.0, e[c] * (1 + 3 * t) + teinte[c] * t) * (1 - m) + chaud[c] * m;
                else if (flou)
                    v = e[c] * g;
                o[c] = uchar(std::lround(v));
            }
            o[3] = 255;
        }
    }
    return im;
}

} // namespace

PanneauEffets::PanneauEffets(QWidget *parent)
    : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    m_recherche = new QLineEdit(this);
    m_recherche->setPlaceholderText(tr("Rechercher un effet…"));
    m_recherche->setClearButtonEnabled(true);
    m_genre = new QComboBox(this);
    m_genre->addItem(tr("Tous les effets"), QString());
    m_genre->addItem(tr("Image"), QStringLiteral("image"));
    m_genre->addItem(tr("Son"), QStringLiteral("son"));
    m_genre->addItem(tr("Ouvertures et fins"), QStringLiteral("fondu"));
    m_genre->addItem(tr("Transitions du son"), QStringLiteral("transition_son"));
    v->addWidget(m_recherche);
    v->addWidget(m_genre);

    m_liste = new ListeEffets(this);
    m_liste->setViewMode(QListView::IconMode);
    m_liste->setResizeMode(QListView::Adjust);
    m_liste->setMovement(QListView::Static);
    m_liste->setWrapping(true);
    m_liste->setSpacing(4);
    m_liste->setWordWrap(true);
    m_liste->setIconSize(APERCU);
    m_liste->setGridSize(QSize(124, 112));
    m_liste->setDragEnabled(true);
    m_liste->setDragDropMode(QAbstractItemView::DragOnly);
    m_liste->setSelectionMode(QAbstractItemView::SingleSelection);
    m_liste->setToolTip(tr("Glisser un effet sur un clip de la ligne de temps, ou double-cliquer dessus pour l'ajouter "
                           "au clip choisi"));
    v->addWidget(m_liste, 1);

    auto ajouter = [this](const QPixmap &pm, const QString &nom, const QString &id, const QString &genre,
                          const QString &aide) {
        auto *it = new QListWidgetItem(QIcon(pm), nom, m_liste);
        it->setData(Qt::UserRole, id);
        it->setData(Qt::UserRole + 1, genre);
        it->setToolTip(QStringLiteral("<b>%1</b><br>%2").arg(nom.toHtmlEscaped(), aide.toHtmlEscaped()));
    };
    // transitions du son : fin, début ou fondu croisé
    {
        int k = 0;
        for (const auto &g : transitions::transitionsSon())
            ajouter(vignettes_panneaux::arrondir(onde(20 + k++, QColor(0x3F, 0xAE, 0x6A))), g.nom, g.cle, QStringLiteral("transition_son"),
                    transitions::aideTransitionSon());
    }
    // ouvertures et fins (fondus du clip)
    for (const auto &g : transitions::genresFondu())
        ajouter(QPixmap(), tr("Fondu : %1").arg(g.nom), QLatin1String(PREFIXE_FONDU) + g.cle,
                QStringLiteral("fondu"),
                tr("Déposé sur la fin d'un clip : fondu de fermeture ; sur son début : fondu d'ouverture."));
    // effets de l'image, images posées par montrer()
    for (const QString &cat : EffetsNoms::categories())
        for (const effets::Definition &d : effets::catalogue()) {
            if (cat != QLatin1String(d.categorie))
                continue;
            ajouter(QPixmap(), EffetsNoms::effet(d.id), QString::fromLatin1(d.id), QStringLiteral("image"),
                    EffetsNoms::description(d.id));
        }
    // effets du son
    int n = 0;
    const QColor accent = palette().color(QPalette::Highlight);
    for (const effets::Definition &d : effets::catalogue())
        if (effets::estSon(d.id))
            ajouter(vignettes_panneaux::arrondir(onde(n++, accent)), EffetsNoms::effet(d.id), QString::fromLatin1(d.id),
                    QStringLiteral("son"), EffetsNoms::description(d.id));

    // sous la souris : le fondu se joue ; l'effet se voit sans, puis avec (et il bouge s'il bouge)
    m_animation = new AnimateurVignettes(m_liste, [this](QListWidgetItem *it, double s) {
        const QString genre = it->data(Qt::UserRole + 1).toString(), id = it->data(Qt::UserRole).toString();
        if (genre == QLatin1String("fondu")) {
            const double niveau = 1 - (std::fmod(s, 2.2) - 0.25) / 1.4;
            return fondre(m_base, id.mid(int(std::strlen(PREFIXE_FONDU))), [=](double) { return niveau; });
        }
        if (genre != QLatin1String("image"))
            return QImage();
        QImage im = m_base.copy();
        if (std::fmod(s, 3.2) > 0.7)
            effets::appliquer(id.toStdString(), im.bits(), im.width(), im.height(), {}, s, uint32_t(s * 25));
        return im;
    });
    montrer({});

    connect(m_recherche, &QLineEdit::textChanged, this, &PanneauEffets::filtrer);
    connect(m_genre, &QComboBox::currentIndexChanged, this, &PanneauEffets::filtrer);
    connect(m_liste, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *it) { emit appliquer(it->data(Qt::UserRole).toString()); });
}

void PanneauEffets::montrer(const QImage &image)
{
    using namespace vignettes_panneaux;
    m_animation->arreter();
    m_base = image.isNull() ? photo(Photo::Effet) : cadrer(image);
    for (int i = 0; i < m_liste->count(); ++i) {
        QListWidgetItem *it = m_liste->item(i);
        const QString genre = it->data(Qt::UserRole + 1).toString(), id = it->data(Qt::UserRole).toString();
        if (genre == QLatin1String("fondu")) { // fin d'un clip : l'image s'efface vers la droite
            it->setIcon(QIcon(arrondir(fondre(m_base, id.mid(int(std::strlen(PREFIXE_FONDU))),
                                              [](double x) { return 1 - (x - 0.35) / 0.6; }))));
        } else if (genre == QLatin1String("image")) {
            QImage im = m_base.copy();
            effets::appliquer(id.toStdString(), im.bits(), im.width(), im.height(), {}, 1.3, 7);
            it->setIcon(QIcon(arrondir(im)));
        }
    }
}

void PanneauEffets::filtrer()
{
    const QString texte = m_recherche->text().trimmed();
    const QString genre = m_genre->currentData().toString();
    for (int i = 0; i < m_liste->count(); ++i) {
        QListWidgetItem *it = m_liste->item(i);
        const bool ok = (genre.isEmpty() || it->data(Qt::UserRole + 1).toString() == genre)
                        && (texte.isEmpty() || it->text().contains(texte, Qt::CaseInsensitive)
                            || it->toolTip().contains(texte, Qt::CaseInsensitive));
        it->setHidden(!ok);
    }
}
