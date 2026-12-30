#include "theme.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QRegularExpression>
#include <QSettings>

#include <cmath>
#include <QPalette>
#include <QPointer>
#include <QPainter>
#include <QProxyStyle>
#include <QPushButton>
#include <QTimer>
#include <QStyleHints>
#include <QStyleOption>

#include <windows.h>

namespace theme {

namespace {

const wchar_t *CLE_ACCENT = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent";
const wchar_t *CLE_THEME = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

Couleurs g_courantes;

// Case à cocher : son bord se confondait avec le fond des cartes ; il est redessiné avec la couleur du texte discret.
class StyleCases : public QProxyStyle
{
public:
    StyleCases() : QProxyStyle(QStringLiteral("Fusion")) {}
    void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
    {
        QProxyStyle::drawPrimitive(e, o, p, w);
        if (e != PE_IndicatorCheckBox && e != PE_IndicatorItemViewItemCheck)
            return;
        QColor bord(g_courantes.discret);
        if (!(o->state & State_Enabled))
            bord.setAlphaF(0.45f);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(bord);
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(QRectF(o->rect).adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
        p->restore();
    }
};

// Valeur binaire lue dans HKEY_CURRENT_USER (vide si absente).
QByteArray registreBinaire(const wchar_t *cle, const wchar_t *nom)
{
    DWORD taille = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, cle, nom, RRF_RT_REG_BINARY, nullptr, nullptr, &taille) != ERROR_SUCCESS)
        return {};
    QByteArray donnees(int(taille), 0);
    if (RegGetValueW(HKEY_CURRENT_USER, cle, nom, RRF_RT_REG_BINARY, nullptr, donnees.data(), &taille)
        != ERROR_SUCCESS)
        return {};
    donnees.resize(int(taille));
    return donnees;
}

// Valeur numérique (DWORD) ; -1 si absente.
long registreNombre(const wchar_t *cle, const wchar_t *nom)
{
    DWORD valeur = 0, taille = sizeof(valeur);
    if (RegGetValueW(HKEY_CURRENT_USER, cle, nom, RRF_RT_REG_DWORD, nullptr, &valeur, &taille) != ERROR_SUCCESS)
        return -1;
    return long(valeur);
}

// La couleur d'accent exacte choisie dans Windows (nuance centrale des 8 nuances préparées par Windows).
QColor accentWindows()
{
    const QByteArray brut = registreBinaire(CLE_ACCENT, L"AccentPalette");
    if (brut.size() >= 28) {
        const auto *o = reinterpret_cast<const unsigned char *>(brut.constData());
        return QColor(o[12], o[13], o[14]);
    }
    const QColor qt = QGuiApplication::palette().color(QPalette::Accent); // repli
    return qt.isValid() ? qt : QColor();
}

double luminance(const QColor &c)
{
    return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF();
}

// Petites flèches des cases à chiffres, dessinées dans la couleur du texte (fichiers SVG temporaires).
QPair<QString, QString> fleches(const QString &couleur)
{
    QDir dossier(QDir::temp().filePath(QStringLiteral("pixane_theme")));
    dossier.mkpath(QStringLiteral("."));
    QStringList chemins;
    const QPair<QString, QString> traces[] = {{QStringLiteral("haut"), QStringLiteral("M2 7 5 3 8 7")},
                                              {QStringLiteral("bas"), QStringLiteral("M2 3 5 7 8 3")}};
    for (const auto &[nom, trace] : traces) {
        QString code = couleur;
        code.remove(QLatin1Char('#'));
        const QString chemin = dossier.filePath(QStringLiteral("fleche_%1_%2.svg").arg(nom, code));
        if (!QFile::exists(chemin)) {
            QFile f(chemin);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 10 10\"><path d=\"%1\" "
                                       "fill=\"none\" stroke=\"%2\" stroke-width=\"1.6\" stroke-linecap=\"round\" "
                                       "stroke-linejoin=\"round\"/></svg>")
                            .arg(trace, couleur)
                            .toUtf8());
            }
        }
        chemins << QDir::fromNativeSeparators(chemin);
    }
    return {chemins.value(0), chemins.value(1)};
}

QString feuilleDeStyle(const Couleurs &c)
{
    const auto [haut, bas] = fleches(c.texte);
    QString s = QStringLiteral(R"(
* { font-family: "Segoe UI Variable Text", "Segoe UI", sans-serif; font-size: 10pt; }
QMainWindow, QDialog { background: @fond; }
QWidget { color: @texte; }
QToolTip { background: @panneau; color: @texte; border: 1px solid @bordure; border-radius: 6px; padding: 4px 8px; }

/* menus */
QMenuBar { background: @fond; padding: 2px 4px; }
QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 6px; }
QMenuBar::item:selected { background: @survol; }
QMenu { background: @panneau; border: 1px solid @bordure; border-radius: 8px; padding: 4px; }
QMenu::item { padding: 6px 28px 6px 12px; border-radius: 6px; }
QMenu::item:selected { background: @accent_doux; }
QMenu::item:disabled { color: @discret; }
QMenu::separator { height: 1px; background: @bordure; margin: 4px 8px; }

/* barres d'outils */
QToolBar { background: @fond; border: none; spacing: 4px; padding: 4px; }
QToolBar::separator { background: @bordure; width: 1px; height: 1px; margin: 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 5px; }
QToolButton:hover { background: @survol; }
QToolButton:pressed { background: @pastille; }
QToolButton:checked { background: @accent_doux; border-color: @accent; }
QToolButton:disabled { color: @discret; }

/* panneaux et cartes */
QDockWidget { color: @discret; font-weight: 600; }
QDockWidget::title { background: @fond; padding: 8px 10px 4px 10px; text-align: left; }
QToolButton#titre_panneau { color: @discret; font-weight: 600; padding: 3px 6px 3px 2px; }
QToolButton#bouton_panneau { padding: 2px; }
QFrame#panneau { background: @panneau; border: 1px solid @bordure; border-radius: 8px; }
QLabel#discret { color: @discret; }
QFrame#carte_prop { background: @panneau; border: 1px solid @bordure; border-radius: 8px; }
QFrame#carte_prop:hover { border-color: @discret; }
QFrame#carte_prop[ouverte="true"] { border-color: @accent; }
QLabel#carte_nom { font-size: 12pt; font-weight: 600; }
QLabel#carte_titre { font-weight: 600; }
QLabel#carte_resume { color: @discret; }
QLabel#carte_point { color: @accent; }
QGroupBox#ligne_prop { background: @fond; border: 1px solid @bordure; border-radius: 6px; margin: 0; padding: 0; }
QGroupBox#ligne_prop[ouverte="true"] { border-color: @discret; }
QLabel#titre_section { color: @discret; font-size: 9pt; font-weight: 600; }

/* Préférences à la façon de TwinPanel : rubriques à gauche, titre de page, libellés discrets au-dessus des champs */
QListWidget#rubriques { background: transparent; border: none; outline: none; }
QListWidget#rubriques::item { padding: 7px 10px; border-radius: 6px; margin: 1px 0; color: @texte; }
QListWidget#rubriques::item:hover { background: @survol; }
QListWidget#rubriques::item:selected { background: @accent_doux; color: @texte; font-weight: 600; }
QTabWidget#pages_options::pane { border: none; }
QScrollArea#zone_options, QWidget#page_options { background: transparent; }
QLabel#titre_page { font-size: 14pt; font-weight: 600; margin-bottom: 4px; }
QWidget#page_options QLabel { color: @discret; }
QWidget#page_options QLabel#titre_page, QWidget#page_options QLabel#valeur { color: @texte; }
QLabel#message_accent { color: @accent; }
QToolButton#depliable { border: none; padding: 4px 0; font-weight: 600; color: @texte; }
QToolButton#depliable:checked, QToolButton#depliable:hover { background: transparent; color: @accent; }

/* boutons */
QPushButton { background: @pastille; border: 1px solid @bordure; border-radius: 6px; padding: 6px 14px; }
QPushButton#etroit { padding: 6px 2px; }
QPushButton:hover { background: @survol; border-color: @accent; }
QPushButton:pressed { background: @accent_doux; }
QPushButton:disabled { color: @discret; }
QPushButton:default, QPushButton#principal { background: @accent; color: @accent_texte; border-color: @accent;
                                             font-weight: 600; }
QPushButton:default:disabled, QPushButton#principal:disabled { background: @survol; color: @discret; border-color: @survol; }
QPushButton:default:hover, QPushButton#principal:hover { background: @accent; border-color: @texte; }

/* champs */
QLineEdit, QSpinBox, QDoubleSpinBox { background: @panneau; border: 1px solid @bordure; border-radius: 6px;
                                      padding: 5px 8px; selection-background-color: @accent; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color: @accent; }
QComboBox { background: @panneau; border: 1px solid @bordure; border-radius: 6px; padding: 5px 8px; }
QComboBox:hover, QComboBox:focus { border-color: @accent; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox::down-arrow { image: url("@bas"); width: 9px; height: 9px; }
QComboBox QAbstractItemView { background: @panneau; border: 1px solid @bordure; outline: 0; padding: 2px;
                              selection-background-color: @accent_doux; selection-color: @texte; }
QRadioButton, QCheckBox { spacing: 8px; }
QSpinBox, QDoubleSpinBox { padding-right: 22px; }
QSpinBox::up-button, QDoubleSpinBox::up-button, QSpinBox::down-button, QDoubleSpinBox::down-button {
    subcontrol-origin: border; width: 18px; border: none; border-left: 1px solid @bordure; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-position: top right; border-top-right-radius: 6px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-position: bottom right;
                                                     border-bottom-right-radius: 6px; }
QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover, QSpinBox::down-button:hover,
QDoubleSpinBox::down-button:hover { background: @survol; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url("@haut"); width: 9px; height: 9px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url("@bas"); width: 9px; height: 9px; }

/* curseur */
QSlider::groove:horizontal { height: 4px; background: @pastille; border-radius: 2px; }
QSlider::sub-page:horizontal { background: @accent; border-radius: 2px; }
QSlider::handle:horizontal { background: @panneau; border: 2px solid @accent; width: 12px; height: 12px;
                             margin: -6px 0; border-radius: 8px; }

/* barre de progression */
QProgressBar { background: @pastille; border: none; border-radius: 6px; height: 12px; text-align: center;
               color: @texte; font-size: 8pt; }
QProgressBar::chunk { background: @accent; border-radius: 6px; }

/* listes (vignettes) */
QListWidget { background: @panneau; border: 1px solid @bordure; border-radius: 8px; padding: 4px; }
QListWidget::item { border-radius: 6px; padding: 4px; }
QListWidget::item:selected { background: @accent_doux; color: @texte; border: 1px solid @accent; }
QListWidget::item:hover { background: @survol; }
QTreeWidget#arbre_projet { background: @panneau; border: 1px solid @bordure; border-radius: 8px; padding: 4px; }
QTreeWidget#arbre_projet::item { padding: 4px 2px; }
QTreeWidget#arbre_projet::item:selected { background: @accent_doux; color: @texte; }
QTreeWidget#arbre_projet::item:hover { background: @survol; }
QTreeWidget#arbre_projet QHeaderView { background: @panneau; border: none; }
QTreeWidget#arbre_projet QHeaderView::section { background: @panneau; color: @discret; border: none;
               border-bottom: 1px solid @bordure; border-right: 1px solid @bordure; padding: 4px 6px; }

/* barre d'état en pastilles */
QStatusBar { background: @fond; }
QStatusBar::item { border: none; }
QLabel#pastille_etat { background: @pastille; border-radius: 10px; padding: 2px 10px; }

/* défilement fin */
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle { background: @bordure; border-radius: 4px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:hover { background: @discret; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* propre à Pixane Video : temps du moniteur */
QLabel#code_temps { font-family: "Cascadia Mono", "Consolas", monospace; font-size: 11pt; color: @texte; }
QLabel#code_temps_total { font-family: "Cascadia Mono", "Consolas", monospace; font-size: 11pt; color: @discret; }
QLineEdit#code_temps { font-family: "Cascadia Mono", "Consolas", monospace; font-size: 11pt; padding: 0 2px; }
)");
    // les noms les plus longs d'abord (accent_doux avant accent)
    const QList<QPair<QString, QString>> remplacements = {
        {QStringLiteral("@accent_texte"), c.accentTexte}, {QStringLiteral("@accent_doux"), c.accentDoux},
        {QStringLiteral("@accent"), c.accent},           {QStringLiteral("@fond"), c.fond},
        {QStringLiteral("@panneau"), c.panneau},         {QStringLiteral("@bordure"), c.bordure},
        {QStringLiteral("@texte"), c.texte},             {QStringLiteral("@discret"), c.discret},
        {QStringLiteral("@pastille"), c.pastille},       {QStringLiteral("@survol"), c.survol},
        {QStringLiteral("@haut"), haut},                 {QStringLiteral("@bas"), bas},
    };
    for (const auto &[cle, valeur] : remplacements)
        s.replace(cle, valeur);
    // police et taille du texte choisies (Préférences > Affichage, comme TwinPanel) : toutes les tailles suivent
    const double rapport = tailleTexte() / double(TAILLE_TEXTE);
    static const QRegularExpression tailles(QStringLiteral("font-size: (\\d+(?:\\.\\d+)?)pt"));
    QString r;
    qsizetype debut = 0;
    auto it = tailles.globalMatch(s);
    while (it.hasNext()) {
        const auto m = it.next();
        r += s.mid(debut, m.capturedStart() - debut);
        r += QStringLiteral("font-size: %1pt").arg(std::round(m.captured(1).toDouble() * rapport * 2) / 2);
        debut = m.capturedEnd();
    }
    r += s.mid(debut);
    if (const QString p = police(); !p.isEmpty())
        r.replace(QStringLiteral("* { font-family: \"Segoe UI Variable Text\""),
                  QStringLiteral("* { font-family: \"%1\", \"Segoe UI Variable Text\"").arg(QString(p).remove(QLatin1Char('"'))));
    return r;
}

} // namespace

Couleurs clair()
{
    return {"#EEF1F5", "#FFFFFF", "#DDE2EA", "#1F2328", "#6B7280", "#E6EAF0", "#E9EDF3", "#DCE1E8",
            "#0F6CBD", "#FFFFFF", "#D6E6F7", "#1F9D55", "#C77700", "#C42B1C", false};
}

Couleurs sombre()
{
    return {"#16181D", "#1E2128", "#2C313A", "#E6E8EB", "#9AA3AF", "#2A2F38", "#262A32", "#111317",
            "#4A9FE8", "#0B1220", "#203A57", "#3FB96E", "#E3A341", "#F06A5C", true};
}

bool windowsSombre()
{
    const long valeur = registreNombre(CLE_THEME, L"AppsUseLightTheme");
    if (valeur < 0)
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    return valeur == 0;
}

QString signatureWindows()
{
    return QString::fromLatin1(registreBinaire(CLE_ACCENT, L"AccentPalette").toHex())
           + QString::number(registreNombre(CLE_THEME, L"AppsUseLightTheme"));
}

namespace {

// Bouton principal (orange) écrit en gras par la feuille de style : Qt calcule sa largeur avec le texte normal et le
// coupe (« Ajoute », « couter le montag »). Largeur minimale refaite pour le texte en gras, à chaque nouveau texte.
class LargeurGras : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::Show && e->type() != QEvent::Paint)
            return false;
        auto *b = qobject_cast<QPushButton *>(o);
        if (!b || b->text().isEmpty() || b->property("pixane_texte_mesure").toString() == b->text())
            return false;
        b->setProperty("pixane_texte_mesure", b->text());
        QTimer::singleShot(0, b, [b = QPointer<QPushButton>(b)] {
            if (!b)
                return;
            QFont gras = b->font();
            gras.setWeight(QFont::DemiBold);
            const QFontMetrics fm(gras);
            int l = fm.horizontalAdvance(QString(b->text()).remove(QLatin1Char('&'))) + 2 * 14 + 4;
            if (!b->icon().isNull())
                l += b->iconSize().width() + 6;
            b->setMinimumWidth(0);
            if (b->sizeHint().width() < l)
                b->setMinimumWidth(l);
        });
        return false;
    }
};

} // namespace

const Couleurs &appliquer(QApplication &app, Mode mode)
{
    static LargeurGras *largeur = [&app] {
        auto *l = new LargeurGras(&app);
        app.installEventFilter(l);
        return l;
    }();
    Q_UNUSED(largeur);
    const bool estSombre = mode == Mode::Auto ? windowsSombre() : mode == Mode::Sombre;
    Couleurs c = estSombre ? sombre() : clair();
    const QColor a = accentWindows();
    if (a.isValid()) {
        // même accent que Windows, dans tous les modes (comme Pixane Photo)
        const QColor f(c.panneau);
        const QColor melange((a.red() + f.red() * 4) / 5, (a.green() + f.green() * 4) / 5,
                             (a.blue() + f.blue() * 4) / 5);
        c.accent = a.name();
        c.accentDoux = melange.name();
        c.accentTexte = luminance(a) > 0.45 ? QStringLiteral("#000000") : QStringLiteral("#FFFFFF");
    }
    QApplication::setStyle(new StyleCases);
    QGuiApplication::styleHints()->setColorScheme(c.sombre ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    QPalette p;
    const QList<QPair<QPalette::ColorRole, QString>> roles = {
        {QPalette::Window, c.fond},          {QPalette::WindowText, c.texte},  {QPalette::Base, c.panneau},
        {QPalette::AlternateBase, c.pastille}, {QPalette::Text, c.texte},      {QPalette::Button, c.pastille},
        {QPalette::ButtonText, c.texte},     {QPalette::Highlight, c.accent},  {QPalette::HighlightedText, c.accentTexte},
        {QPalette::ToolTipBase, c.panneau},  {QPalette::ToolTipText, c.texte}, {QPalette::PlaceholderText, c.discret},
    };
    for (const auto &[role, couleur] : roles)
        p.setColor(role, QColor(couleur));
    for (auto role : {QPalette::ButtonText, QPalette::WindowText, QPalette::Text})
        p.setColor(QPalette::Disabled, role, QColor(c.discret));
    QApplication::setPalette(p);
    QApplication::setFont(QFont(police().isEmpty() ? QStringLiteral("Segoe UI") : police(), tailleTexte()));
    app.setStyleSheet(feuilleDeStyle(c));
    g_courantes = c;
    return g_courantes;
}

QString police()
{
    return QSettings().value(QStringLiteral("affichage/police")).toString().trimmed();
}

int tailleTexte()
{
    const int t = QSettings().value(QStringLiteral("affichage/taille_texte"), TAILLE_TEXTE).toInt();
    return t >= 9 && t <= 28 ? t : TAILLE_TEXTE;
}

const Couleurs &courantes()
{
    return g_courantes;
}

QString nomMode(Mode mode)
{
    switch (mode) {
    case Mode::Clair: return QStringLiteral("clair");
    case Mode::Sombre: return QStringLiteral("sombre");
    default: return QStringLiteral("auto");
    }
}

Mode modeDepuisNom(const QString &nom)
{
    if (nom == QLatin1String("clair"))
        return Mode::Clair;
    if (nom == QLatin1String("sombre"))
        return Mode::Sombre;
    return Mode::Auto;
}

} // namespace theme
