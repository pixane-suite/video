#include "aide.h"
#include "journal_bord.h"
#include "aidants.h"
#include "signature_maj.h"

#include "langue.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace aide {

// Page de texte dont les images (tutoriels) sont mises à la largeur de la page, bien lissées.
class PageTexte : public QTextBrowser
{
public:
    explicit PageTexte(QWidget *parent)
        : QTextBrowser(parent)
    {
        m_attente.setSingleShot(true);
        QObject::connect(&m_attente, &QTimer::timeout, this, [this] { // largeur changée : images refaites
            const int y = verticalScrollBar()->value();
            QTextBrowser::setHtml(m_html);
            verticalScrollBar()->setValue(y);
        });
    }
    void montrer(const QString &html, const QString &dossier = QString())
    {
        m_html = html;
        m_dossier = dossier;
        setHtml(html);
    }

protected:
    QVariant loadResource(int type, const QUrl &nom) override
    {
        if (type != QTextDocument::ImageResource || m_dossier.isEmpty() || nom.path().contains(QLatin1String("..")))
            return QTextBrowser::loadResource(type, nom);
        QImage im(m_dossier + QLatin1Char('/') + nom.path());
        if (im.isNull())
            return {};
        const double e = devicePixelRatioF();
        const int barre = verticalScrollBar()->sizeHint().width();
        const int place = std::max(200, width() - barre - 2 * int(document()->documentMargin()) - 8);
        const int l = std::min(place, im.width()); // jamais agrandie
        im = im.scaledToWidth(int(std::lround(l * e)), Qt::SmoothTransformation);
        im.setDevicePixelRatio(e);
        return im;
    }
    void resizeEvent(QResizeEvent *ev) override
    {
        QTextBrowser::resizeEvent(ev);
        if (!m_dossier.isEmpty() && ev->oldSize().width() != ev->size().width())
            m_attente.start(120);
    }

private:
    QString m_html, m_dossier;
    QTimer m_attente;
};

namespace {

QString tr(const char *texte)
{
    return QCoreApplication::translate("aide", texte);
}

const char *const DEPOT = "pixane-suite/video";

// Le guide et la licence existent en français et en anglais : toute autre langue les affiche en anglais.
bool anglais()
{
    return langue::actuelle() != QLatin1String("fr");
}

// Un fichier livré à côté du programme (installation) ; sinon celui des sources (version de travail).
QString fichierLivre(const QString &relatif)
{
    const QString aCote = QCoreApplication::applicationDirPath() + QLatin1Char('/') + relatif;
    if (QFileInfo::exists(aCote))
        return aCote;
#ifdef PIXANE_RACINE
    const QString source = QStringLiteral(PIXANE_RACINE) + QLatin1Char('/') + relatif;
    if (QFileInfo::exists(source))
        return source;
#endif
    return aCote;
}

QString lireTexte(const QString &chemin)
{
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    QString t = QString::fromUtf8(f.readAll());
    if (t.startsWith(QChar(0xFEFF)))
        t.remove(0, 1);
    return t;
}

QString sansAccents(const QString &t)
{
    const QString d = t.toLower().normalized(QString::NormalizationForm_D);
    QString r;
    r.reserve(d.size());
    for (QChar ch : d)
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    return r;
}

PageTexte *pageDeTexte(const theme::Couleurs &c, QWidget *parent, int marge)
{
    auto *page = new PageTexte(parent);
    page->setOpenExternalLinks(true);
    page->document()->setDocumentMargin(marge);
    page->setStyleSheet(QStringLiteral("QTextBrowser { background: %1; border: 1px solid %2; border-radius: 8px; }")
                            .arg(c.panneau, c.bordure));
    return page;
}

void boutonFermer(QDialog *d, QVBoxLayout *lay)
{
    auto *b = new QDialogButtonBox(QDialogButtonBox::Close, d);
    b->button(QDialogButtonBox::Close)->setText(tr("Fermer"));
    QObject::connect(b, &QDialogButtonBox::rejected, d, &QDialog::reject);
    lay->addWidget(b);
}

// Gras, italique, `code` et liens dans une ligne de texte.
QString enLigne(const QString &brut, const theme::Couleurs &c)
{
    QString t = brut.toHtmlEscaped();
    static const QRegularExpression code(QStringLiteral("`([^`]+)`"));
    t.replace(code, QStringLiteral("<code style='background:%1;font-family:Consolas'>&nbsp;\\1&nbsp;</code>")
                        .arg(c.pastille));
    static const QRegularExpression gras(QStringLiteral("\\*\\*(.+?)\\*\\*"));
    t.replace(gras, QStringLiteral("<b>\\1</b>"));
    static const QRegularExpression italique(QStringLiteral("(?<![\\w*])\\*(?!\\s)(.+?)(?<!\\s)\\*(?![\\w*])"));
    t.replace(italique, QStringLiteral("<i>\\1</i>"));
    static const QRegularExpression lien(QStringLiteral("\\[([^\\]]+)\\]\\((https?://[^)]+)\\)"));
    t.replace(lien, QStringLiteral("<a href='\\2' style='color:%1'>\\1</a>").arg(c.accent));
    return t;
}

QStringList cellules(const QString &ligne)
{
    QString l = ligne.trimmed();
    while (l.startsWith(QLatin1Char('|')))
        l.remove(0, 1);
    while (l.endsWith(QLatin1Char('|')))
        l.chop(1);
    QStringList r = l.split(QLatin1Char('|'));
    for (QString &x : r)
        x = x.trimmed();
    return r;
}

} // namespace

// ====================================================================== Markdown -> HTML (le strict nécessaire)
QString markdownHtml(const QString &md, const theme::Couleurs &c)
{
    QStringList sortie;
    QStringList para;
    struct Element {
        int niveau;
        QString genre; // ul / ol
        QStringList lignes;
    };
    QList<Element> liste;
    QList<QStringList> tableau;

    auto viderPara = [&] {
        if (!para.isEmpty()) {
            sortie << QStringLiteral("<p>%1</p>").arg(enLigne(para.join(QLatin1Char(' ')), c));
            para.clear();
        }
    };
    auto viderListe = [&] {
        if (liste.isEmpty())
            return;
        QStringList pile;
        for (const Element &e : liste) {
            while (pile.size() > e.niveau + 1)
                sortie << QStringLiteral("</%1>").arg(pile.takeLast());
            while (pile.size() < e.niveau + 1) {
                pile << e.genre;
                sortie << QStringLiteral("<%1 style='margin-top:2px;margin-bottom:2px'>").arg(e.genre);
            }
            sortie << QStringLiteral("<li style='margin-bottom:3px'>%1</li>").arg(enLigne(e.lignes.join(' '), c));
        }
        while (!pile.isEmpty())
            sortie << QStringLiteral("</%1>").arg(pile.takeLast());
        liste.clear();
    };
    auto viderTableau = [&] {
        if (tableau.isEmpty())
            return;
        sortie << QStringLiteral("<table cellspacing='0' cellpadding='6' width='100%' "
                                 "style='border-collapse:collapse;border:1px solid %1;margin:6px 0'>")
                      .arg(c.bordure);
        for (int i = 0; i < tableau.size(); ++i) {
            const QString fond = i == 0 ? c.pastille : (i % 2 == 0 ? c.survol : c.panneau);
            const QString balise = i == 0 ? QStringLiteral("th") : QStringLiteral("td");
            QString cases;
            for (const QString &x : tableau[i])
                cases += QStringLiteral("<%1 align='left' style='border:1px solid %2'>%3</%1>")
                             .arg(balise, c.bordure, enLigne(x, c));
            sortie << QStringLiteral("<tr style='background:%1'>%2</tr>").arg(fond, cases);
        }
        sortie << QStringLiteral("</table>");
        tableau.clear();
    };
    auto vider = [&] {
        viderPara();
        viderListe();
        viderTableau();
    };

    static const QRegularExpression separation(QStringLiteral("^\\|[\\s:|-]+\\|?$"));
    static const QRegularExpression puce(QStringLiteral("^([-*]|\\d+\\.)\\s+(.*)$"));
    for (const QString &brut : md.split(QLatin1Char('\n'))) {
        QString ligne = brut;
        while (!ligne.isEmpty() && ligne.back().isSpace())
            ligne.chop(1);
        int retrait = 0;
        while (retrait < ligne.size() && ligne[retrait].isSpace())
            ++retrait;
        const QString net = ligne.trimmed();
        if (net.isEmpty() || net == QLatin1String("---") || net.startsWith(QLatin1String("<!--"))) {
            vider();
            continue;
        }
        if (net.startsWith(QLatin1Char('|'))) {
            viderPara();
            viderListe();
            if (!separation.match(net).hasMatch())
                tableau << cellules(net);
            continue;
        }
        viderTableau();
        static const QRegularExpression image(QStringLiteral("^!\\[([^\\]]*)\\]\\(([^)]+)\\)$"));
        if (const auto mi = image.match(net); mi.hasMatch()) {
            vider();
            sortie << QStringLiteral("<p style='margin-top:8px;margin-bottom:10px'><img src='%1'></p>")
                          .arg(mi.captured(2).toHtmlEscaped());
            continue;
        }
        if (net.startsWith(QLatin1Char('#'))) {
            vider();
            int n = 0;
            while (n < net.size() && net[n] == QLatin1Char('#'))
                ++n;
            const int taille = n == 1 ? 20 : n == 2 ? 18 : n == 3 ? 14 : 13;
            sortie << QStringLiteral("<p style='font-size:%1pt;font-weight:600;margin-top:14px;margin-bottom:4px'>"
                                     "%2</p>")
                          .arg(taille)
                          .arg(enLigne(net.mid(n).trimmed(), c));
            continue;
        }
        const auto m = puce.match(net);
        if (m.hasMatch()) {
            viderPara();
            const int niveau = std::min(retrait / 2, 3);
            liste << Element{niveau, m.captured(1).at(0).isDigit() ? QStringLiteral("ol") : QStringLiteral("ul"),
                             {m.captured(2)}};
            continue;
        }
        if (net.startsWith(QLatin1Char('>'))) {
            vider();
            QString t = net;
            while (!t.isEmpty() && (t[0] == QLatin1Char('>') || t[0] == QLatin1Char(' ')))
                t.remove(0, 1);
            sortie << QStringLiteral("<table cellpadding='8' width='100%' style='background:%1;margin:6px 0'>"
                                     "<tr><td>%2</td></tr></table>")
                          .arg(c.accentDoux, enLigne(t, c));
            continue;
        }
        if (!liste.isEmpty() && retrait > 0) { // suite de l'élément de liste
            liste.last().lignes << net;
        } else {
            viderListe();
            para << net;
        }
    }
    vider();
    return sortie.join(QLatin1Char('\n'));
}

// ====================================================================== guide
QString fichierGuide()
{
    return fichierLivre(anglais() ? QStringLiteral("docs/guide.en.md") : QStringLiteral("docs/guide.fr.md"));
}

QString fichierLicence()
{
    return fichierLivre(anglais() ? QStringLiteral("LICENSE.en.txt") : QStringLiteral("LICENSE"));
}

QString dossierTutoriels()
{
    return fichierLivre(anglais() ? QStringLiteral("docs/tutoriels/en") : QStringLiteral("docs/tutoriels/fr"));
}

QList<Chapitre> tutoriels()
{
    QList<Chapitre> resultat;
    const QDir d(dossierTutoriels());
    for (const QString &nom : d.entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name)) {
        const QString md = lireTexte(d.filePath(nom)).trimmed();
        const QString titre = md.section(QLatin1Char('\n'), 0, 0).trimmed();
        if (titre.startsWith(QLatin1String("# ")))
            resultat << Chapitre{titre.mid(2).trimmed(), md.section(QLatin1Char('\n'), 1)};
    }
    return resultat;
}

// Découpe le guide en chapitres (titres « ## ») ; ce qui précède le premier sert d'introduction.
QList<Chapitre> chapitres(const QString &md)
{
    QList<Chapitre> resultat;
    QString titre;
    bool dansChapitre = false;
    QStringList lignes, intro;
    for (const QString &ligne : md.split(QLatin1Char('\n'))) {
        if (ligne.startsWith(QLatin1String("## "))) {
            if (dansChapitre)
                resultat << Chapitre{titre, lignes.join(QLatin1Char('\n'))};
            titre = ligne.mid(3).trimmed();
            lignes.clear();
            dansChapitre = true;
        } else if (!dansChapitre) {
            if (!ligne.startsWith(QLatin1String("# ")))
                intro << ligne;
        } else {
            lignes << ligne;
        }
    }
    if (dansChapitre)
        resultat << Chapitre{titre, lignes.join(QLatin1Char('\n'))};
    const QString debut = intro.join(QLatin1Char('\n')).trimmed();
    if (!resultat.isEmpty() && !debut.isEmpty())
        resultat[0].texte = debut + QStringLiteral("\n\n---\n\n") + resultat[0].texte;
    return resultat;
}

FenetreGuide::FenetreGuide(QWidget *parent, bool tutos)
    : QDialog(parent)
    , m_c(theme::courantes())
    , m_tutos(tutos)
{
    setWindowTitle(tutos ? tr("Tutoriels de Pixane Video") : tr("Guide de Pixane Video"));
    setWindowFlag(Qt::WindowMaximizeButtonHint, true);
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(m * 90, m * 63);
    m_tous = tutos ? tutoriels() : chapitres(lireTexte(fichierGuide()));
    if (m_tous.isEmpty())
        m_tous << (tutos ? Chapitre{tr("Tutoriels"), tr("Les tutoriels sont introuvables : %1")
                                                          .arg(QDir::toNativeSeparators(dossierTutoriels()))}
                         : Chapitre{tr("Guide"), tr("Le guide est introuvable : %1")
                                                      .arg(QDir::toNativeSeparators(fichierGuide()))});

    auto *lay = new QVBoxLayout(this);
    auto *sep = new QSplitter(Qt::Horizontal, this);
    auto *gauche = new QWidget(sep);
    auto *lg = new QVBoxLayout(gauche);
    lg->setContentsMargins(0, 0, 0, 0);
    m_recherche = new QLineEdit(gauche);
    m_recherche->setPlaceholderText(tutos ? tr("Rechercher dans les tutoriels") : tr("Rechercher dans le guide"));
    m_recherche->setClearButtonEnabled(true);
    connect(m_recherche, &QLineEdit::textChanged, this, &FenetreGuide::filtrer);
    lg->addWidget(m_recherche);
    m_liste = new QListWidget(gauche);
    m_liste->setWordWrap(true);
    connect(m_liste, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *it) { montrer(it); });
    lg->addWidget(m_liste, 1);
    sep->addWidget(gauche);
    m_page = pageDeTexte(m_c, sep, 18);
    sep->addWidget(m_page);
    sep->setSizes({m * 27, m * 63});
    sep->setStretchFactor(1, 1);
    lay->addWidget(sep, 1);
    boutonFermer(this, lay);
    auto *chercher = new QShortcut(QKeySequence::Find, this);
    connect(chercher, &QShortcut::activated, m_recherche, qOverload<>(&QWidget::setFocus));
    filtrer(QString());
}

void FenetreGuide::ouvrir(const QString &chapitre)
{
    m_recherche->clear();
    if (!chapitre.isEmpty())
        for (int i = 0; i < m_liste->count(); ++i)
            if (m_liste->item(i)->text().contains(chapitre, Qt::CaseInsensitive)) {
                m_liste->setCurrentRow(i);
                break;
            }
    show();
    raise();
    activateWindow();
}

void FenetreGuide::filtrer(const QString &texte)
{
    const QString cle = sansAccents(texte.trimmed());
    m_liste->clear();
    for (int i = 0; i < m_tous.size(); ++i) {
        const Chapitre &ch = m_tous[i];
        if (cle.isEmpty() || sansAccents(ch.titre + QLatin1Char('\n') + ch.texte).contains(cle)) {
            auto *it = new QListWidgetItem(ch.titre, m_liste);
            it->setData(Qt::UserRole, i);
        }
    }
    if (m_liste->count())
        m_liste->setCurrentRow(0);
    else
        m_page->montrer(QStringLiteral("<p style='color:%1'>%2</p>")
                            .arg(m_c.discret, (m_tutos ? tr("Rien trouvé dans les tutoriels.")
                                                       : tr("Rien trouvé dans le guide.")).toHtmlEscaped()));
}

void FenetreGuide::montrer(QListWidgetItem *item)
{
    if (!item)
        return;
    const Chapitre &ch = m_tous[item->data(Qt::UserRole).toInt()];
    QString corps = markdownHtml(ch.texte, m_c);
    const QString cle = m_recherche->text().trimmed();
    if (!cle.isEmpty()) { // surligner le mot cherché (hors balises)
        const QRegularExpression motif(QLatin1Char('(') + QRegularExpression::escape(cle.toHtmlEscaped()) +
                                           QLatin1Char(')'),
                                       QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression texteHorsBalises(QStringLiteral(">[^<]+"));
        QString r;
        qsizetype dernier = 0;
        auto it = texteHorsBalises.globalMatch(corps);
        while (it.hasNext()) {
            const auto m = it.next();
            r += corps.mid(dernier, m.capturedStart() - dernier);
            QString morceau = m.captured();
            morceau.replace(motif, QStringLiteral("<span style='background:%1'>\\1</span>").arg(m_c.accentDoux));
            r += morceau;
            dernier = m.capturedEnd();
        }
        r += corps.mid(dernier);
        corps = r;
    }
    m_page->montrer(QStringLiteral("<div style='color:%1'><p style='font-size:20pt;font-weight:600;"
                                   "margin-bottom:6px'>%2</p>%3</div>")
                        .arg(m_c.texte, ch.titre.toHtmlEscaped(), corps),
                    m_tutos ? dossierTutoriels() : QString());
}

// ====================================================================== éléments tiers
FenetreTiers::FenetreTiers(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Éléments tiers"));
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(m * 78, m * 56);
    const theme::Couleurs &c = theme::courantes();
    struct Composant {
        QString nom, url, role, licence;
    };
    const QList<Composant> livres = {
        {"Qt 6.10", "https://www.qt.io", tr("Fenêtres, boutons, dessin, réseau"), "LGPL-3.0"},
        {"MLT 7.42", "https://www.mltframework.org", tr("Moteur de montage : lecture, effets, exportation"),
         "LGPL-2.1"},
        {"FFmpeg 9.0", "https://ffmpeg.org", tr("Lecture et écriture des vidéos et des sons (version LGPL)"),
         "LGPL-2.1+"},
        {"dav1d", "https://code.videolan.org/videolan/dav1d", tr("Lecture des vidéos AV1"), "BSD-2-Clause"},
        {"libvpx", "https://chromium.googlesource.com/webm/libvpx", tr("Vidéos VP8 / VP9 (WebM)"), "BSD-3-Clause"},
        {"SVT-AV1", "https://gitlab.com/AOMediaCodec/SVT-AV1", tr("Exportation en AV1"), "BSD-3-Clause-Clear"},
        {"OpenH264", "https://www.openh264.org", tr("Exportation en H.264 sans carte NVIDIA"), "BSD-2-Clause"},
        {"Opus", "https://opus-codec.org", tr("Son Opus"), "BSD-3-Clause"},
        {"LAME", "https://lame.sourceforge.io", tr("Son MP3"), "LGPL-2.0"},
        {"libogg / libvorbis", "https://xiph.org", tr("Son Ogg Vorbis"), "BSD-3-Clause"},
        {"libass, FriBidi, HarfBuzz, FreeType", "https://github.com/libass/libass", tr("Sous-titres et textes"),
         "ISC, LGPL-2.1, MIT, FTL"},
        {"soxr", "https://sourceforge.net/projects/soxr/", tr("Changement de fréquence du son"), "LGPL-2.1"},
        {"libwebp", "https://chromium.googlesource.com/webm/libwebp", tr("Images WebP"), "BSD-3-Clause"},
        {"SDL2", "https://www.libsdl.org", tr("Sortie du son"), "zlib"},
        {"RtAudio", "https://github.com/thestk/rtaudio", tr("Sortie du son"), "MIT"},
        {"libebur128", "https://github.com/jiixyj/libebur128", tr("Mesure du volume"), "MIT"},
        {"libxml2", "https://gitlab.gnome.org/GNOME/libxml2", tr("Lecture des montages (XML)"), "MIT"},
        {"whisper.cpp / ggml", "https://github.com/ggml-org/whisper.cpp", tr("Sous-titres automatiques (IA)"),
         "MIT"},
        {"ONNX Runtime", "https://github.com/microsoft/onnxruntime", tr("Détourage des personnes (IA)"), "MIT"},
        {"DirectML", "https://github.com/microsoft/DirectML", tr("Calcul de l'IA par la carte graphique"),
         "Microsoft (redistribuable)"},
    };
    const QList<Composant> telecharges = {
        {"Whisper large-v3-turbo", "https://github.com/openai/whisper", tr("Sous-titres automatiques"), "MIT"},
        {"MODNet", "https://github.com/ZHKKKe/MODNet", tr("Détourage des personnes"), "Apache-2.0"},
        {"SAM 2.1", "https://github.com/facebookresearch/sam2", tr("Suivre un élément qui bouge"), "Apache-2.0"},
        {"HT-Demucs", "https://github.com/facebookresearch/demucs", tr("Voix et musique"), "MIT"},
    };
    auto tableau = [&](const QList<Composant> &items) {
        QString lignes = QStringLiteral("<tr style='background:%1'>").arg(c.pastille);
        for (const QString &t : {tr("Élément"), tr("Rôle"), tr("Licence")})
            lignes += QStringLiteral("<th align='left' style='border:1px solid %1'>%2</th>")
                          .arg(c.bordure, t.toHtmlEscaped());
        lignes += QStringLiteral("</tr>");
        for (int i = 0; i < items.size(); ++i) {
            const Composant &x = items[i];
            lignes += QStringLiteral("<tr style='background:%1'><td style='border:1px solid %2'><a href='%3' "
                                     "style='color:%4'>%5</a></td><td style='border:1px solid %2'>%6</td>"
                                     "<td style='border:1px solid %2'>%7</td></tr>")
                          .arg(i % 2 ? c.survol : c.panneau, c.bordure, x.url, c.accent, x.nom.toHtmlEscaped(),
                               x.role.toHtmlEscaped(), x.licence.toHtmlEscaped());
        }
        return QStringLiteral("<table cellspacing='0' cellpadding='6' width='100%' style='border-collapse:collapse;"
                              "margin:6px 0'>%1</table>")
            .arg(lignes);
    };
    const QString titre = QStringLiteral("<p style='font-size:13pt;font-weight:600;margin-top:12px'>%1</p>");
    const QString texte =
        QStringLiteral("<div style='color:%1'><p>%2</p>").arg(c.texte,
            tr("Programmes et modèles d'autres auteurs utilisés par Pixane Video. Ils restent sous leur propre "
               "licence : la licence de Pixane Video ne s'applique pas à eux. Clic sur un nom : site du projet et "
               "texte complet de sa licence.").toHtmlEscaped())
        + titre.arg(tr("Livrés avec Pixane Video").toHtmlEscaped()) + tableau(livres)
        + titre.arg(tr("Téléchargés seulement si vous le demandez (Préférences > Intelligence artificielle)")
                        .toHtmlEscaped())
        + tableau(telecharges)
        + QStringLiteral("<p style='color:%1'>%2</p></div>")
              .arg(c.discret,
                   tr("Aucun composant sous GPL n'est livré : l'exportation H.264 / H.265 passe par la carte "
                      "graphique (NVENC) ou par OpenH264. MLT est livré avec une petite correction (fichier "
                      "licences\\mlt-pixane.patch). Textes des licences : dossier « licences » de Pixane Video.")
                       .toHtmlEscaped());
    auto *lay = new QVBoxLayout(this);
    auto *page = pageDeTexte(c, this, 14);
    page->setHtml(texte);
    lay->addWidget(page, 1);
    boutonFermer(this, lay);
}

// ====================================================================== licence
QLabel *imageLicence(int largeur, QWidget *parent)
{
    QPixmap pm(anglais() ? QStringLiteral(":/licence-pixane-en.png") : QStringLiteral(":/licence-pixane.png"));
    if (pm.isNull())
        return nullptr;
    const qreal ratio = parent ? parent->devicePixelRatioF() : qApp->devicePixelRatio();
    pm = pm.scaledToWidth(qRound(largeur * ratio), Qt::SmoothTransformation);
    pm.setDevicePixelRatio(ratio);
    auto *l = new QLabel(parent);
    l->setObjectName("image_licence");
    l->setPixmap(pm);
    l->setAlignment(Qt::AlignCenter);
    l->setToolTip(tr("Licence Pixane : gratuit, non commercial, modifiable"));
    return l;
}

FenetreLicence::FenetreLicence(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Licence Pixane 1.3"));
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(m * 66, m * 56);
    QString texte = lireTexte(fichierLicence());
    if (texte.isEmpty())
        texte = tr("Le texte de la licence est introuvable : %1").arg(QDir::toNativeSeparators(fichierLicence()));
    auto *lay = new QVBoxLayout(this);
    if (QLabel *image = imageLicence(m * 48, this))
        lay->addWidget(image);
    if (anglais()) {
        auto *note = new QLabel(tr("Traduction de courtoisie : seul le texte français (fichier LICENSE) fait foi."),
                                this);
        note->setWordWrap(true);
        lay->addWidget(note);
    }
    auto *boite = new QPlainTextEdit(texte, this);
    boite->setReadOnly(true);
    boite->setFont(QFont(QStringLiteral("Consolas"), 10));
    lay->addWidget(boite, 1);
    boutonFermer(this, lay);
}

// ====================================================================== à propos
APropos::APropos(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("À propos de Pixane Video"));
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    auto *lay = new QVBoxLayout(this);
    auto *haut = new QHBoxLayout;
    auto *logo = new QLabel(this);
    logo->setPixmap(QIcon(QStringLiteral(":/pixane-video.svg")).pixmap(96, 96));
    haut->addWidget(logo, 0, Qt::AlignTop);
    auto *texte = new QLabel(
        QStringLiteral("<h2 style='margin:0'>Pixane Video %1</h2><p style='margin-top:2px'><i>%2</i></p>")
                .arg(QStringLiteral(PIXANE_VERSION), tr("Fait partie de la Suite Pixane."))
            + tr("<p>Logiciel de montage vidéo, avec IA sur votre PC.</p>"
                 "<p>Pixane Video est pensé pour celles et ceux qui débutent en montage vidéo, ou qui en ont peu "
                 "l'expérience : les outils vont à l'essentiel, l'IA se charge du travail difficile et le guide "
                 "explique chaque fonction pas à pas. Pixane Video n'a pas la prétention de remplacer des "
                 "programmes comme Premiere Pro, DaVinci Resolve ou Kdenlive, qui restent la référence pour un "
                 "travail poussé : il veut rendre le montage vidéo accessible à tous.</p>"
                 "<p>© 2026 Georges Christophe (chrypox)<br>Licence Pixane 1.3 : gratuit, code source disponible, "
                 "non commercial. Modifications permises en gardant le nom de l'auteur et la même licence.</p>"
                 "<p>Construit avec Qt, MLT et FFmpeg (LGPL). IA : whisper.cpp et ONNX Runtime (MIT), modèles "
                 "Whisper (MIT), MODNet (Apache-2.0) et HT-Demucs (MIT), téléchargés seulement à la demande.</p>"),
        this);
    texte->setWordWrap(true);
    texte->setTextFormat(Qt::RichText);
    texte->setMinimumWidth(m * 36);
    haut->addWidget(texte, 1);
    lay->addLayout(haut);
    if (QLabel *image = imageLicence(m * 40, this))
        lay->addWidget(image);
    auto *liens = new QHBoxLayout;
    auto bouton = [&](const QString &nom, auto action) {
        auto *b = new QPushButton(nom, this);
        connect(b, &QPushButton::clicked, this, action);
        liens->addWidget(b);
    };
    auto *ia = new QLabel(QStringLiteral("<i>%1</i>").arg(
        tr("« Je ne suis pas développeur : c'est une IA qui a tapé l'essentiel du code, moi j'ai donné les idées. Si ça ne "
           "vous convient pas, à vous de vibe coder la vôtre ! »")), this);
    ia->setTextFormat(Qt::RichText);
    ia->setWordWrap(true);
    lay->addWidget(ia);
    auto *local = new QLabel(tr("L'IA de Pixane travaille sur votre ordinateur, pas en ligne. Un service payant sur de "
                                "gros serveurs sera souvent plus rapide : un peu d'attente, c'est le compromis que Pixane "
                                "vous propose. En échange, c'est gratuit et vos vidéos restent chez vous. Plus votre "
                                "ordinateur est puissant, plus c'est rapide."), this);
    local->setWordWrap(true);
    lay->addWidget(local);
    auto *merci = new QLabel(aidants::texteAPropos(QStringLiteral("Pixane Video")), this);
    merci->setWordWrap(true);
    lay->addWidget(merci);
    bouton(tr("Licence"), [this] { FenetreLicence(this).exec(); });
    bouton(tr("Éléments tiers"), [this] { FenetreTiers(this).exec(); });
    bouton(tr("Guide"), [this] {
        accept();
        emit guideDemande();
    });
    bouton(tr("Page GitHub"), [] { QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/%1").arg(QLatin1String(DEPOT)))); });
    lay->addLayout(liens);
    boutonFermer(this, lay);
}

// ====================================================================== mises à jour
namespace {

QList<int> numeros(const QString &v)
{
    QList<int> r;
    static const QRegularExpression chiffres(QStringLiteral("\\d+"));
    auto it = chiffres.globalMatch(v);
    while (it.hasNext() && r.size() < 3)
        r << it.next().captured().toInt();
    if (r.isEmpty())
        r << 0;
    return r;
}

// Identifiant de l'installateur (AppId, installateur\PixaneVideo.iss) ; essais avec des réglages à part : un autre.
QString identifiant()
{
    const QString essai = qEnvironmentVariable("PIXANE_ESSAI_APPID");
    return !essai.isEmpty() && qEnvironmentVariableIsSet("PIXANE_REGLAGES")
               ? essai
               : QStringLiteral("{D6D96532-2AA7-496C-BD94-E5C0C1F19C2D}");
}

QString g_prete; // installateur vérifié, lancé à la fermeture

// Le fichier Pixane-Video-Setup-x.y.z-64bits.exe d'une version publiée, avec son empreinte ; rien sans empreinte.
MisesAJour::Installateur installateurDe(const QJsonArray &fichiers)
{
    static const QRegularExpression nomAttendu(QStringLiteral("^Pixane-Video-Setup-[0-9.]+-64bits\\.exe$"));
    QString manifeste, sig;
    for (const QJsonValue &x : fichiers) {
        const QJsonObject f = x.toObject();
        if (f.value("name").toString() == QLatin1String("pixane-maj.json"))
            manifeste = f.value("browser_download_url").toString();
        else if (f.value("name").toString() == QLatin1String("pixane-maj.json.sig"))
            sig = f.value("browser_download_url").toString();
    }
    for (const QJsonValue &x : fichiers) {
        const QJsonObject f = x.toObject();
        const QString nom = f.value("name").toString(), empreinte = f.value("digest").toString();
        const QString url = f.value("browser_download_url").toString();
        const qint64 taille = qint64(f.value("size").toDouble());
        if (nomAttendu.match(nom).hasMatch() && empreinte.startsWith(QLatin1String("sha256:")) && empreinte.size() == 71
            && !url.isEmpty() && taille > 0)
            return {nom, url, empreinte.mid(7).toLower(), taille, manifeste, sig};
    }
    return {};
}

// Petit fichier téléchargé d'un coup (manifeste et signature) ; vide en cas d'erreur.
QByteArray telechargerPetit(QNetworkAccessManager *reseau, const QString &adresse)
{
    if (adresse.isEmpty())
        return {};
    QNetworkRequest demande{QUrl(adresse)};
    demande.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("PixaneVideo/" PIXANE_VERSION));
    demande.setTransferTimeout(15000);
    QNetworkReply *r = reseau->get(demande);
    QEventLoop boucle;
    QObject::connect(r, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
    if (!r->isFinished())
        boucle.exec();
    const QByteArray d = r->error() == QNetworkReply::NoError ? r->read(1 << 20) : QByteArray();
    r->deleteLater();
    return d;
}

// Avec la clé de la Suite dans le programme, seule une version signée par l'auteur s'installe toute seule.
bool installableSeul(const MisesAJour::Installateur &i)
{
    return !i.nom.isEmpty() && (signature::clePublique().isEmpty() || (!i.manifeste.isEmpty() && !i.signature.isEmpty()));
}

bool bonFichier(const QString &chemin, const MisesAJour::Installateur &i)
{
    QFile f(chemin);
    if (f.size() != i.taille || !f.open(QIODevice::ReadOnly))
        return false;
    QCryptographicHash h(QCryptographicHash::Sha256);
    return h.addData(&f) && QString::fromLatin1(h.result().toHex()) == i.empreinte;
}

// Notes de plusieurs versions en un seul texte Markdown (titres des notes descendus d'un cran).
QString texteNouveautes(const QList<MisesAJour::Version> &versions)
{
    QStringList morceaux;
    static const QRegularExpression titres(QStringLiteral("^(#+)"), QRegularExpression::MultilineOption);
    for (const auto &v : versions) {
        QString notes = v.notes;
        if (notes.isEmpty())
            notes = tr("(pas de notes pour cette version)");
        else
            notes.replace(titres, QStringLiteral("#\\1"));
        morceaux << QStringLiteral("## Pixane Video %1\n\n%2").arg(v.numero, notes);
    }
    return morceaux.join(QStringLiteral("\n\n"));
}

} // namespace

bool MisesAJour::plusRecente(const QString &distante, const QString &locale)
{
    const QList<int> a = numeros(distante), b = numeros(locale);
    return std::lexicographical_compare(b.begin(), b.end(), a.begin(), a.end());
}

QList<MisesAJour::Version> MisesAJour::plusRecentes(const QByteArray &json, const QString &locale)
{
    QList<Version> r;
    const QString pageDefaut = QStringLiteral("https://github.com/%1/releases/latest").arg(DEPOT);
    for (const QJsonValue &x : QJsonDocument::fromJson(json).array()) {
        const QJsonObject d = x.toObject();
        if (d.value("draft").toBool())
            continue;
        QString v = d.value("tag_name").toString();
        while (v.startsWith(QLatin1Char('v')) || v.startsWith(QLatin1Char('V')))
            v.remove(0, 1);
        if (!v.isEmpty() && plusRecente(v, locale)) {
            const QString page = d.value("html_url").toString();
            r << Version{v, d.value("body").toString().trimmed(), page.isEmpty() ? pageDefaut : page,
                         installateurDe(d.value("assets").toArray())};
        }
    }
    std::sort(r.begin(), r.end(), [](const Version &a, const Version &b) {
        const QList<int> x = numeros(a.numero), y = numeros(b.numero);
        return std::lexicographical_compare(y.begin(), y.end(), x.begin(), x.end());
    });
    return r;
}

QString MisesAJour::portee()
{
    const QString ici = QDir::cleanPath(QCoreApplication::applicationDirPath());
    if (!QFileInfo::exists(ici + QStringLiteral("/unins000.exe")))
        return {};
    const QString cle = QStringLiteral("\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\%1_is1").arg(identifiant());
    for (const auto &[racine, option] : {std::pair{"HKEY_CURRENT_USER", "/CURRENTUSER"}, std::pair{"HKEY_LOCAL_MACHINE", "/ALLUSERS"}}) {
        const QSettings s(QLatin1String(racine) + cle, QSettings::NativeFormat);
        const QString d = QDir::cleanPath(QDir::fromNativeSeparators(s.value("Inno Setup: App Path").toString()));
        if (!d.isEmpty() && d.compare(ici, Qt::CaseInsensitive) == 0)
            return QLatin1String(option);
    }
    return {};
}

void MisesAJour::installerSiPrete()
{
    if (g_prete.isEmpty())
        return;
    // sans questions, dans le dossier actuel, à la même portée ; /MISEAJOUR : réglages gardés, Pixane Video rouvert
    QProcess p;
    p.setProgram(g_prete);
    p.setNativeArguments(QStringLiteral("/SILENT /SUPPRESSMSGBOXES /NORESTART /MISEAJOUR /DIR=\"%1\" %2 /LANG=%3")
                             .arg(QDir::toNativeSeparators(QDir::cleanPath(QCoreApplication::applicationDirPath())), portee(),
                                  anglais() ? QStringLiteral("english") : QStringLiteral("french")));
    const bool ok = p.startDetached();
    jb::ecrire(jb::Partie::MisesAJour, ok ? jb::Niveau::Info : jb::Niveau::Erreur, ok ? "Mise à jour : installateur lancé" : "Mise à jour : l'installateur n'a pas pu être lancé");
}

void MisesAJour::installer(const Version &version)
{
    QWidget *f = m_fenetre;
    if (!f || version.installateur.nom.isEmpty() || portee().isEmpty())
        return;
    const QString titre = tr("Mise à jour");
    Version v = version;
    if (!signature::clePublique().isEmpty()) {
        // signature de l'auteur : l'empreinte et la taille viennent du manifeste signé, pas de GitHub
        const QByteArray manifeste = telechargerPetit(m_reseau, v.installateur.manifeste);
        const QByteArray sig = telechargerPetit(m_reseau, v.installateur.signature);
        QString empreinte;
        qint64 taille = 0;
        if (manifeste.isEmpty() || sig.isEmpty() || !signature::verifier(manifeste, sig, signature::clePublique())
            || !signature::fichierDuManifeste(manifeste, QStringLiteral("Pixane Video"), v.numero, v.installateur.nom,
                                              &empreinte, &taille)) {
            QMessageBox::warning(f, titre,
                                 manifeste.isEmpty() || sig.isEmpty()
                                     ? tr("La signature de cette version n'a pas pu être téléchargée (connexion à "
                                          "Internet ?). Rien n'a été installé. Réessayez plus tard.")
                                     : tr("La signature de cette version n'est pas celle de l'auteur de Pixane Video : "
                                          "par sécurité, rien n'a été installé."));
            return;
        }
        jb::ecrire(jb::Partie::MisesAJour, jb::Niveau::Info, "Mise à jour %s : signature vérifiée", v.numero.toUtf8().constData());
        v.installateur.empreinte = empreinte;
        v.installateur.taille = taille;
    }
    const QString dossier = QDir::tempPath() + QStringLiteral("/Pixane-Video-mise-a-jour");
    QDir().mkpath(dossier);
    const QString fini = dossier + QLatin1Char('/') + v.installateur.nom, partiel = fini + QStringLiteral(".part");
    if (!bonFichier(fini, v.installateur)) { // sinon : déjà téléchargé
        QFile sortie(partiel);
        if (!sortie.open(QIODevice::WriteOnly)) {
            QMessageBox::warning(f, titre, tr("Impossible d'écrire dans le dossier temporaire."));
            return;
        }
        QProgressDialog avance(tr("Téléchargement de Pixane Video %1…").arg(v.numero), tr("Annuler"), 0, 1000, f);
        avance.setWindowTitle(titre);
        avance.setWindowModality(Qt::WindowModal);
        avance.setMinimumDuration(0);
        avance.setAutoClose(false);
        avance.setAutoReset(false);
        QNetworkRequest demande{QUrl(v.installateur.url)};
        demande.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("PixaneVideo/" PIXANE_VERSION));
        demande.setTransferTimeout(30000);
        QNetworkReply *r = m_reseau->get(demande);
        connect(r, &QNetworkReply::readyRead, &sortie, [&sortie, r] { sortie.write(r->readAll()); });
        connect(r, &QNetworkReply::downloadProgress, &avance, [&](qint64 recu, qint64) {
            const QLocale l;
            avance.setValue(int(std::min<qint64>(1000, recu * 1000 / v.installateur.taille)));
            avance.setLabelText(tr("Téléchargement de Pixane Video %1…").arg(v.numero) + QLatin1Char('\n')
                                + tr("%1 sur %2").arg(l.formattedDataSize(recu, 0), l.formattedDataSize(v.installateur.taille, 0)));
        });
        connect(&avance, &QProgressDialog::canceled, r, &QNetworkReply::abort);
        QEventLoop boucle;
        connect(r, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
        if (!r->isFinished())
            boucle.exec();
        sortie.write(r->readAll());
        sortie.close();
        const auto erreur = r->error();
        r->deleteLater();
        avance.hide();
        if (erreur != QNetworkReply::NoError || !bonFichier(partiel, v.installateur)) {
            jb::ecrire(jb::Partie::MisesAJour, erreur == QNetworkReply::OperationCanceledError ? jb::Niveau::Info : jb::Niveau::Erreur,
                       "Mise à jour : téléchargement %s (code %d)", erreur == QNetworkReply::OperationCanceledError ? "annulé" : erreur != QNetworkReply::NoError ? "coupé" : "incomplet ou faux", int(erreur));
            QFile::remove(partiel);
            if (erreur != QNetworkReply::OperationCanceledError)
                QMessageBox::warning(f, titre,
                                     erreur != QNetworkReply::NoError
                                         ? tr("Le téléchargement a été coupé (connexion à Internet ?). Réessayez plus tard.")
                                         : tr("Le fichier téléchargé n'est pas complet ou pas le bon (vérification de "
                                              "l'empreinte) : rien n'a été installé. Réessayez plus tard."));
            return;
        }
        QFile::remove(fini);
        QFile::rename(partiel, fini);
        jb::ecrire(jb::Partie::MisesAJour, jb::Niveau::Info, "Mise à jour %s : téléchargée et vérifiée (%.1f Mo)", v.numero.toUtf8().constData(), v.installateur.taille / 1048576.0);
    }
    const bool essai = qEnvironmentVariableIsSet("PIXANE_ESSAI_MAJ") && qEnvironmentVariableIsSet("PIXANE_REGLAGES");
    if (!essai
        && QMessageBox::question(f, titre,
                                 tr("Pixane Video %1 est téléchargé et vérifié.\n\nPixane Video va se fermer, installer la "
                                    "mise à jour (une petite fenêtre montre l'avancement), puis se rouvrir.")
                                     .arg(v.numero),
                                 QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok)
               != QMessageBox::Ok)
        return;
    g_prete = fini;
    if (!f->close()) {
        g_prete.clear(); // fermeture refusée (montage pas enregistré, exportation en cours) : rien
        jb::ecrire(jb::Partie::MisesAJour, jb::Niveau::Info, "Mise à jour : fermeture refusée, rien d'installé");
    }
}

MisesAJour::MisesAJour(QWidget *fenetre)
    : QObject(fenetre)
    , m_fenetre(fenetre)
    , m_reseau(new QNetworkAccessManager(this))
{
}

void MisesAJour::chercher(bool silencieux)
{
    if (m_enCours)
        return;
    if (silencieux && QApplication::activeModalWidget()) { // une question est affichée : attendre la réponse, jamais par-dessus
        QTimer::singleShot(2000, this, [this] { chercher(true); });
        return;
    }
    m_enCours = true;
    QString adresse = QStringLiteral("https://api.github.com/repos/%1/releases?per_page=50").arg(DEPOT);
    const bool essai = qEnvironmentVariableIsSet("PIXANE_ESSAI_MAJ") && qEnvironmentVariableIsSet("PIXANE_REGLAGES");
    if (essai) // essais : une fausse liste de versions, installée sans questions
        adresse = qEnvironmentVariable("PIXANE_ESSAI_MAJ");
    QNetworkRequest demande{QUrl(adresse)};
    demande.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("PixaneVideo/" PIXANE_VERSION));
    demande.setRawHeader("Accept", "application/vnd.github+json");
    demande.setTransferTimeout(10000);
    QNetworkReply *reponse = m_reseau->get(demande);
    connect(reponse, &QNetworkReply::finished, this, [this, reponse, silencieux, essai] {
        reponse->deleteLater();
        m_enCours = false;
        QWidget *f = m_fenetre;
        if (!f)
            return;
        const int code = reponse->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reponse->error() != QNetworkReply::NoError)
            jb::ecrire(jb::Partie::MisesAJour, silencieux ? jb::Niveau::Info : jb::Niveau::Erreur, "Recherche de mise à jour impossible (code %d, réseau %d)", code, int(reponse->error()));
        if (reponse->error() != QNetworkReply::NoError) {
            if (silencieux)
                return;
            QString message;
            if (code == 404)
                message = tr("Aucune version publiée trouvée sur GitHub (la page n'est peut-être pas encore "
                             "publique).");
            else if (code > 0)
                message = tr("GitHub ne répond pas correctement (erreur %1).").arg(code);
            else
                message = tr("Pas de connexion à Internet, ou GitHub est injoignable.");
            QMessageBox::information(f, tr("Mise à jour"), message);
            return;
        }
        const QList<Version> versions = plusRecentes(reponse->readAll(), QStringLiteral(PIXANE_VERSION));
        jb::ecrire(jb::Partie::MisesAJour, jb::Niveau::Info, versions.isEmpty() ? "Recherche de mise à jour : à jour" : "Recherche de mise à jour : version %s disponible",
                   versions.isEmpty() ? "" : versions.first().numero.toUtf8().constData());
        if (versions.isEmpty()) {
            if (!silencieux)
                QMessageBox::information(f, tr("Mise à jour"), tr("Pixane Video est à jour."));
            return;
        }
        if (silencieux && QApplication::activeModalWidget()) { // question ouverte pendant la recherche
            QTimer::singleShot(2000, this, [this] { chercher(true); });
            return;
        }
        if (essai) {
            installer(versions.first());
            return;
        }
        // nouvelle version : ce qui change dans toutes les versions pas encore installées
        QDialog d(f);
        d.setWindowTitle(tr("Mise à jour"));
        const int m = d.fontMetrics().horizontalAdvance(QLatin1Char('M'));
        d.resize(m * 54, m * 44);
        auto *lay = new QVBoxLayout(&d);
        QString titre = tr("<b>Pixane Video %1 est disponible</b> (vous avez la %2).")
                            .arg(versions.first().numero, QStringLiteral(PIXANE_VERSION));
        if (versions.size() > 1)
            titre += QLatin1Char(' ') + tr("%1 versions depuis la vôtre.").arg(versions.size());
        auto *t = new QLabel(titre, &d);
        t->setWordWrap(true);
        lay->addWidget(t);
        lay->addWidget(new QLabel(tr("Ce qui change :"), &d));
        auto *notes = new QTextBrowser(&d);
        notes->setOpenExternalLinks(true);
        notes->setMarkdown(texteNouveautes(versions));
        lay->addWidget(notes, 1);
        auto *boutons = new QDialogButtonBox(&d);
        // « Télécharger et installer » : logiciel installé, et version avec un installateur vérifiable ; sinon la page
        const bool automatique = installableSeul(versions.first().installateur) && !portee().isEmpty();
        QPushButton *telecharger = boutons->addButton(automatique ? tr("Télécharger et installer") : tr("Télécharger"),
                                                      QDialogButtonBox::AcceptRole);
        telecharger->setDefault(true);
        if (automatique) {
            telecharger->setToolTip(tr("Pixane Video télécharge la nouvelle version (%1), la vérifie, se ferme, l'installe sans "
                                       "questions puis se rouvre.")
                                        .arg(QLocale().formattedDataSize(versions.first().installateur.taille, 0)));
            auto *page = boutons->addButton(tr("Voir sur GitHub"), QDialogButtonBox::ActionRole);
            connect(page, &QPushButton::clicked, &d, [&d, &versions] {
                QDesktopServices::openUrl(QUrl(versions.first().page));
                d.reject();
            });
        }
        boutons->addButton(tr("Plus tard"), QDialogButtonBox::RejectRole);
        connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        lay->addWidget(boutons);
        if (d.exec() != QDialog::Accepted)
            return;
        if (automatique)
            installer(versions.first());
        else
            QDesktopServices::openUrl(QUrl(versions.first().page));
    });
}

} // namespace aide
