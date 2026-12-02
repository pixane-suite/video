#include "dialogue_multicam.h"

#include "moteur.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

DialogueMulticam::DialogueMulticam(const QStringList &videos, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Multicaméra"));
    auto *l = new QVBoxLayout(this);
    auto *texte = new QLabel(tr("Cochez les prises d'un même moment filmé par plusieurs caméras (ou téléphones). Elles "
                                "sont calées entre elles grâce à leur son, puis posées chacune sur sa piste ; au-dessus, "
                                "la piste du résultat montre une caméra à la fois : choisissez-la pendant la lecture "
                                "(touches 1 à 9 ou panneau des caméras)."),
                             this);
    texte->setWordWrap(true);
    l->addWidget(texte);
    m_liste = new QListWidget(this);
    for (const QString &v : videos) {
        auto *it = new QListWidgetItem(QFileInfo(v).fileName(), m_liste);
        it->setData(Qt::UserRole, v);
        it->setToolTip(v);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(Qt::Unchecked);
    }
    m_liste->setDragDropMode(QAbstractItemView::InternalMove); // l'ordre = numéros des caméras
    l->addWidget(m_liste, 1);
    auto *f = new QFormLayout;
    m_son = new QComboBox(this);
    f->addRow(tr("Son gardé :"), m_son);
    l->addLayout(f);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = boutons->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Caler et poser"));
    l->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_liste, &QListWidget::itemChanged, this, &DialogueMulticam::majSon);
    connect(m_liste->model(), &QAbstractItemModel::rowsMoved, this, &DialogueMulticam::majSon);
    majSon();
    resize(fontMetrics().averageCharWidth() * 70, fontMetrics().height() * 24);
}

QStringList DialogueMulticam::fichiers() const
{
    QStringList r;
    for (int i = 0; i < m_liste->count(); ++i)
        if (m_liste->item(i)->checkState() == Qt::Checked)
            r << m_liste->item(i)->data(Qt::UserRole).toString();
    return r;
}

int DialogueMulticam::son() const
{
    return std::max(0, m_son->currentIndex());
}

void DialogueMulticam::majSon()
{
    const QString avant = m_son->currentData().toString();
    m_son->clear();
    const QStringList f = fichiers();
    for (int k = 0; k < f.size(); ++k)
        m_son->addItem(tr("Caméra %1 : %2").arg(k + 1).arg(QFileInfo(f[k]).fileName()), f[k]);
    m_son->setCurrentIndex(std::max(0, int(f.indexOf(avant))));
    if (m_ok)
        m_ok->setEnabled(f.size() >= 2);
}

// ---------------------------------------------------------------------------------------------------------------

PanneauAngles::PanneauAngles(Moteur *moteur, QWidget *parent)
    : QWidget(parent, Qt::Tool)
    , m_moteur(moteur)
{
    setWindowTitle(tr("Caméras"));
    auto *l = new QVBoxLayout(this);
    m_grille = new QGridLayout;
    l->addLayout(m_grille, 1);
    m_aide = new QLabel(tr("Clic ou touche 1 à 9 : cette caméra à partir de la tête de lecture (aussi pendant la "
                           "lecture). Espace : lecture / pause."),
                        this);
    m_aide->setWordWrap(true);
    l->addWidget(m_aide);
    m_minuterie = new QTimer(this);
    m_minuterie->setInterval(300);
    connect(m_minuterie, &QTimer::timeout, this, &PanneauAngles::majImages);
    m_minuterie->start();
    connect(m_moteur, &Moteur::montageChange, this, [this] {
        if (m_boutons.size() != m_moteur->nombreAngles())
            construire();
        m_dernierePosition = -1;
    });
    construire();
    resize(fontMetrics().averageCharWidth() * 90, fontMetrics().height() * 22);
}

void PanneauAngles::construire()
{
    qDeleteAll(m_boutons);
    m_boutons.clear();
    const int n = m_moteur->nombreAngles();
    const int colonnes = n <= 4 ? 2 : 3;
    for (int a = 1; a <= n; ++a) {
        auto *b = new QToolButton(this);
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        b->setCheckable(true);
        b->setAutoRaise(true);
        connect(b, &QToolButton::clicked, this, [this, a] { basculer(a); });
        m_grille->addWidget(b, (a - 1) / colonnes, (a - 1) % colonnes);
        m_boutons << b;
    }
    m_dernierePosition = -1;
    majImages();
}

void PanneauAngles::basculer(int angle)
{
    if (angle >= 1 && angle <= m_moteur->nombreAngles())
        m_moteur->basculerAngle(angle, m_moteur->position());
    m_dernierePosition = -1;
    majImages();
}

void PanneauAngles::keyPressEvent(QKeyEvent *e)
{
    if (e->key() >= Qt::Key_1 && e->key() <= Qt::Key_9 && e->modifiers() == Qt::NoModifier) {
        basculer(e->key() - Qt::Key_0);
        return;
    }
    if (e->key() == Qt::Key_Space) {
        m_moteur->lireOuPause();
        return;
    }
    QWidget::keyPressEvent(e);
}

void PanneauAngles::majImages()
{
    if (!isVisible() || m_boutons.isEmpty())
        return;
    const int pos = m_moteur->position(), choisi = m_moteur->angleA(pos);
    if (pos == m_dernierePosition && choisi == m_dernierAngle)
        return;
    m_dernierePosition = pos;
    m_dernierAngle = choisi;
    const QSize tm = m_moteur->tailleImage();
    for (int a = 1; a <= m_boutons.size(); ++a) {
        QToolButton *b = m_boutons[a - 1];
        const QSize place = b->size() - QSize(10, 10);
        QSize t = tm.scaled(place.expandedTo(QSize(32, 18)), Qt::KeepAspectRatio);
        t = QSize(std::max(16, t.width() / 2 * 2), std::max(16, t.height() / 2 * 2));
        const int id = m_moteur->clipAngle(a, pos);
        QImage im = id ? m_moteur->imageDuClip(id, pos, t) : QImage();
        QPixmap px(t);
        px.fill(Qt::black);
        {
            QPainter p(&px);
            if (!im.isNull())
                p.drawImage(QRect(QPoint(), t), im);
            if (a == choisi) { // la caméra montrée : cadre rouge (« à l'antenne »)
                p.setPen(QPen(QColor(0xe5, 0x39, 0x35), 6));
                p.drawRect(QRect(QPoint(), t).adjusted(3, 3, -3, -3));
            }
            // numéro et nom, sur un bandeau sombre en bas de l'image
            const QString nom = id ? tr("%1 · Caméra %1").arg(a) : tr("%1 · (pas d'image ici)").arg(a);
            const int h = fontMetrics().height() + 8;
            p.fillRect(QRect(6, t.height() - h - 6, fontMetrics().horizontalAdvance(nom) + 16, h), QColor(0, 0, 0, 170));
            p.setPen(Qt::white);
            p.setFont(font());
            p.drawText(QRect(14, t.height() - h - 6, t.width(), h), Qt::AlignVCenter | Qt::AlignLeft, nom);
        }
        b->setIconSize(t);
        b->setIcon(QIcon(px));
        b->setChecked(a == choisi);
        b->setToolTip(tr("Caméra %1 (touche %1)").arg(a));
    }
}
