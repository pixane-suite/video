#include "panneau_effets.h"

#include "effets_image.h"
#include "effets_noms.h"
#include "transitions.h"

#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include <cmath>

namespace {

constexpr QSize APERCU(96, 54);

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

// image d'exemple : ciel, soleil, maison, herbe (les effets de l'image sont montrés dessus)
QImage exemple(QSize t)
{
    QImage im(t, QImage::Format_RGBA8888);
    QPainter p(&im);
    QLinearGradient ciel(0, 0, 0, t.height());
    ciel.setColorAt(0, QColor(60, 110, 190));
    ciel.setColorAt(1, QColor(170, 200, 235));
    p.fillRect(im.rect(), ciel);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const double k = t.width() / 96.0;
    p.setBrush(QColor(255, 225, 120));
    p.drawEllipse(QPointF(24 * k, 16 * k), 8 * k, 8 * k);
    p.setBrush(QColor(80, 160, 90));
    p.drawRect(QRectF(0, 40 * k, t.width(), t.height()));
    p.setBrush(QColor(220, 80, 70));
    p.drawRect(QRectF(56 * k, 26 * k, 24 * k, 16 * k));
    p.setBrush(QColor(120, 60, 50));
    p.drawPolygon(QPolygonF({QPointF(53 * k, 27 * k), QPointF(68 * k, 16 * k), QPointF(83 * k, 27 * k)}));
    p.end();
    return im;
}

QPixmap arrondi(const QImage &brut)
{
    QPixmap pm(brut.size());
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(pm.rect()).adjusted(1, 1, -1, -1), 12, 12);
    p.setClipPath(forme);
    p.drawImage(0, 0, brut);
    p.end();
    pm.setDevicePixelRatio(2);
    return pm;
}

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

// fin d'un clip : l'image d'exemple qui s'efface vers la droite selon le genre
QImage fin(const QString &genre)
{
    const QSize t = APERCU * 2;
    const QImage base = exemple(t);
    QImage im = base.copy();
    for (int x = 0; x < t.width(); ++x) {
        const double niveau = std::clamp(1.0 - (x - t.width() * 0.35) / (t.width() * 0.6), 0.0, 1.0);
        for (int y = 0; y < t.height(); ++y) {
            QColor c = base.pixelColor(x, y);
            if (genre == QLatin1String("blanc")) {
                c = QColor::fromRgbF(c.redF() * niveau + 1 - niveau, c.greenF() * niveau + 1 - niveau, c.blueF() * niveau + 1 - niveau);
            } else if (genre == QLatin1String("transparent")) {
                const bool clair = ((x / 12) + (y / 12)) % 2;
                const double f = clair ? 0.45 : 0.3;
                c = QColor::fromRgbF(c.redF() * niveau + f * (1 - niveau), c.greenF() * niveau + f * (1 - niveau),
                                     c.blueF() * niveau + f * (1 - niveau));
            } else if (genre == QLatin1String("film")) {
                const double u = 1 - niveau, m = u * u * (3 - 2 * u);
                auto canal = [&](double v, double teinte, double blanc) {
                    return std::min(1.0, v * (1 + 3 * u) + teinte * u) * (1 - m) + blanc * m;
                };
                c = QColor::fromRgbF(canal(c.redF(), 0.9, 1), canal(c.greenF(), 0.42, 0.93), canal(c.blueF(), 0.1, 0.8));
            } else {
                c = QColor::fromRgbF(c.redF() * niveau, c.greenF() * niveau, c.blueF() * niveau);
            }
            im.setPixelColor(x, y, c);
        }
    }
    if (genre == QLatin1String("flou")) { // flou qui grandit vers la droite (petit aperçu : moyenne locale)
        QImage f = im.copy();
        for (int x = 0; x < t.width(); ++x) {
            const int r = int((1 - std::clamp(1.0 - (x - t.width() * 0.35) / (t.width() * 0.6), 0.0, 1.0)) * 7);
            if (r < 1)
                continue;
            for (int y = 0; y < t.height(); ++y) {
                double s[3] = {0, 0, 0};
                int n = 0;
                for (int dy = -r; dy <= r; dy += 2)
                    for (int dx = -r; dx <= r; dx += 2) {
                        const QColor q = im.pixelColor(std::clamp(x + dx, 0, t.width() - 1), std::clamp(y + dy, 0, t.height() - 1));
                        s[0] += q.redF(), s[1] += q.greenF(), s[2] += q.blueF(), ++n;
                    }
                f.setPixelColor(x, y, QColor::fromRgbF(s[0] / n, s[1] / n, s[2] / n));
            }
        }
        im = f;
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
            ajouter(arrondi(onde(20 + k++, QColor(0x3F, 0xAE, 0x6A))), g.nom, g.cle, QStringLiteral("transition_son"),
                    transitions::aideTransitionSon());
    }
    // ouvertures et fins (fondus du clip)
    for (const auto &g : transitions::genresFondu())
        ajouter(arrondi(fin(g.cle)), tr("Fondu : %1").arg(g.nom), QLatin1String(PREFIXE_FONDU) + g.cle,
                QStringLiteral("fondu"),
                tr("Déposé sur la fin d'un clip : fondu de fermeture ; sur son début : fondu d'ouverture."));
    // effets de l'image, montrés sur l'image d'exemple
    const QImage base = exemple(APERCU * 2);
    for (const QString &cat : EffetsNoms::categories())
        for (const effets::Definition &d : effets::catalogue()) {
            if (cat != QLatin1String(d.categorie))
                continue;
            QImage im = base.copy();
            effets::appliquer(d.id, im.bits(), im.width(), im.height(), {}, 1.3, 7);
            ajouter(arrondi(im), EffetsNoms::effet(d.id), QString::fromLatin1(d.id), QStringLiteral("image"),
                    EffetsNoms::description(d.id));
        }
    // effets du son
    int n = 0;
    const QColor accent = palette().color(QPalette::Highlight);
    for (const effets::Definition &d : effets::catalogue())
        if (effets::estSon(d.id))
            ajouter(arrondi(onde(n++, accent)), EffetsNoms::effet(d.id), QString::fromLatin1(d.id),
                    QStringLiteral("son"), EffetsNoms::description(d.id));

    connect(m_recherche, &QLineEdit::textChanged, this, &PanneauEffets::filtrer);
    connect(m_genre, &QComboBox::currentIndexChanged, this, &PanneauEffets::filtrer);
    connect(m_liste, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *it) { emit appliquer(it->data(Qt::UserRole).toString()); });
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
