#include "icones.h"

#include "theme.h"

#include <QAction>
#include <QMenu>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

namespace icones {

namespace {

// Tracés sur une grille de 24 × 24, trait de 1,8 ; stroke="A" = couleur d'accent.
const QHash<QString, QString> &dessins()
{
    static const QHash<QString, QString> d = {
        // repris de Pixane Photo
        {"ouvrir", R"(<path d="M3.5 18.5V6a1.5 1.5 0 0 1 1.5-1.5h4l2 2.5h7.5A1.5 1.5 0 0 1 20 8.5V10"/><path d="M3.5 18.5 6 11.5a1.5 1.5 0 0 1 1.4-1h13a1 1 0 0 1 1 1.3l-2.2 6.4a1.5 1.5 0 0 1-1.4 1H5a1.5 1.5 0 0 1-1.5-1.2z"/>)"},
        {"enregistrer", R"(<path d="M5 3.5h11l4 4V19a1.5 1.5 0 0 1-1.5 1.5h-13A1.5 1.5 0 0 1 3.5 19V5A1.5 1.5 0 0 1 5 3.5z"/><path d="M7.5 3.5V8h7V3.5M7 20.5v-6.5h10v6.5"/>)"},
        {"annuler", R"(<path d="M9 14 4 9l5-5"/><path d="M4 9h10.5a5.5 5.5 0 0 1 0 11H11"/>)"},
        {"retablir", R"(<path d="M15 14l5-5-5-5"/><path d="M20 9H9.5a5.5 5.5 0 0 0 0 11H13"/>)"},
        {"zoom_plus", R"(<circle cx="10.5" cy="10.5" r="6.5"/><path d="M15.5 15.5 21 21M10.5 7.5v6M7.5 10.5h6"/>)"},
        {"zoom_moins", R"(<circle cx="10.5" cy="10.5" r="6.5"/><path d="M15.5 15.5 21 21M7.5 10.5h6"/>)"},
        {"recadrer", R"(<path d="M7 3v14h14"/><path d="M3 7h14v14"/><path stroke="A" d="M10 10h4v4"/>)"},
        {"ajuster", R"(<path d="M4 9V5a1 1 0 0 1 1-1h4M15 4h4a1 1 0 0 1 1 1v4M20 15v4a1 1 0 0 1-1 1h-4M9 20H5a1 1 0 0 1-1-1v-4"/><rect x="8" y="8" width="8" height="8" rx="1"/>)"},
        {"soleil", R"(<circle cx="12" cy="12" r="4"/><path d="M12 2.5v2M12 19.5v2M4.6 4.6 6 6M18 18l1.4 1.4M2.5 12h2M19.5 12h2M4.6 19.4 6 18M18 6l1.4-1.4"/>)"},
        {"lune", R"(<path d="M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z"/>)"},
        {"ajouter", R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 8v8M8 12h8"/>)"},
        {"supprimer", R"(<path d="M4 7h16M9.5 7V4.5h5V7M6 7l1 12.5a1.5 1.5 0 0 0 1.5 1.5h7a1.5 1.5 0 0 0 1.5-1.5L18 7"/><path d="M10 11v6M14 11v6"/>)"},
        {"reglages", R"(<path d="M4 6.5h9M17 6.5h3M4 12h3M11 12h9M4 17.5h11M19 17.5h1"/><path stroke="A" d="M15 4.5v4M9 10v4M17 15.5v4"/>)"},
        {"place_prop", R"(<path d="M12 3v18M3 12h18"/><path stroke="A" d="M9 6l3-3 3 3M9 18l3 3 3-3M6 9l-3 3 3 3M18 9l3 3-3 3"/>)"},
        {"effets_prop", R"(<path d="M5 20l10-10"/><path stroke="A" d="M17 3v5M14.5 5.5h5M20 12v4M18 14h4M9 4v3M7.5 5.5h3"/>)"},
        {"masque_prop", R"(<rect x="3.5" y="5" width="17" height="14" rx="1.5" stroke-dasharray="3 2.4"/><circle stroke="A" cx="12" cy="10.5" r="2"/><path stroke="A" d="M8 17c.5-3 7.5-3 8 0"/>)"},
        {"calque", R"(<path d="M12 4l9 4.5-9 4.5-9-4.5z"/><path stroke="A" d="M3 13l9 4.5 9-4.5"/>)"},
        {"anim_prop", R"(<path d="M3 17c4 0 4-10 9-10s5 10 9 10"/><circle stroke="A" cx="12" cy="7" r="2.2"/>)"},
        {"couleurs_prop", R"(<circle cx="12" cy="12" r="8.5"/><path stroke="A" d="M12 3.5v17M12 8h7.5M12 12h8.5M12 16h7.5"/>)"},
        {"vitesse_prop", R"(<path d="M4 17a8.5 8.5 0 1 1 16 0"/><path stroke="A" d="M12 15l4-5"/>)"},
        {"fondu_prop", R"(<rect x="3.5" y="6" width="17" height="12" rx="1.5"/><path stroke="A" d="M4 18L12 6"/>)"},
        {"texte", R"(<path d="M5 6.5V4.5h14v2M12 4.5v15M9 19.5h6"/>)"},
        {"info", R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 11v5.5"/><path stroke="A" d="M12 7.6v.2"/>)"},
        {"oeil", R"(<path d="M2.5 12S6 5.5 12 5.5 21.5 12 21.5 12 18 18.5 12 18.5 2.5 12 2.5 12z"/><circle cx="12" cy="12" r="3"/>)"},
        // propres à Pixane Video
        {"importer", R"(<path d="M3.5 18.5V6a1.5 1.5 0 0 1 1.5-1.5h4l2 2.5h8A1.5 1.5 0 0 1 20.5 8.5v10A1.5 1.5 0 0 1 19 20H5a1.5 1.5 0 0 1-1.5-1.5z"/><path stroke="A" d="M12 9.5v7M9 13.5l3 3 3-3"/>)"},
        {"lecture", R"(<path stroke="A" d="M8 5.5v13l10.5-6.5z"/>)"},
        {"pause", R"(<path stroke="A" d="M9 5.5v13M15 5.5v13"/>)"},
        {"arret", R"(<rect stroke="A" x="6.5" y="6.5" width="11" height="11" rx="1.2"/>)"},
        {"debut", R"(<path d="M6 5.5v13"/><path stroke="A" d="M18 5.5v13L9 12z"/>)"},
        {"fin", R"(<path d="M18 5.5v13"/><path stroke="A" d="M6 5.5v13L15 12z"/>)"},
        {"image_prec", R"(<path d="M14.5 6.5 9 12l5.5 5.5"/>)"},
        {"image_suiv", R"(<path d="M9.5 6.5 15 12l-5.5 5.5"/>)"},
        {"film", R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/><path d="M7.5 4.5v15M16.5 4.5v15M3.5 9h4M3.5 15h4M16.5 9h4M16.5 15h4"/>)"},
        {"son", R"(<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z"/><path stroke="A" d="M15.5 9a4 4 0 0 1 0 6M18 6.5a7.5 7.5 0 0 1 0 11"/>)"},
        {"image", R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/><circle stroke="A" cx="9" cy="9.5" r="1.8"/><path d="M3.5 17l5-5 4 4 2.5-2.5 5.5 5.5"/>)"},
        {"couper", R"(<circle cx="6.5" cy="17.5" r="3"/><circle cx="17.5" cy="17.5" r="3"/><path d="M8.6 15.4 17 4M15.4 15.4 7 4"/><path stroke="A" d="M12 9.5v.01"/>)"},
        {"exporter", R"(<path d="M20.5 14v4.5A1.5 1.5 0 0 1 19 20H5a1.5 1.5 0 0 1-1.5-1.5V14"/><path stroke="A" d="M12 15.5V4.5M8 8.5l4-4 4 4"/>)"},
        {"dossier", R"(<path d="M3.5 18.5V6a1.5 1.5 0 0 1 1.5-1.5h4l2 2.5h8A1.5 1.5 0 0 1 20.5 8.5v10A1.5 1.5 0 0 1 19 20H5a1.5 1.5 0 0 1-1.5-1.5z"/>)"},
        {"deplie", R"(<path d="M6.5 9.5 12 15l5.5-5.5"/>)"},
        {"detacher", R"(<rect x="4" y="9" width="11" height="11" rx="1.5"/><path d="M9 5.5A1.5 1.5 0 0 1 10.5 4h8A1.5 1.5 0 0 1 20 5.5v8a1.5 1.5 0 0 1-1.5 1.5"/>)"},
        {"fermer", R"(<path d="M6.5 6.5l11 11M17.5 6.5l-11 11"/>)"},
        {"aimant",R"(<path d="M5.5 4.5v8a6.5 6.5 0 0 0 13 0v-8"/><path stroke="A" d="M5.5 4.5h3.5v3H5.5zM15 4.5h3.5v3H15z"/><path d="M9 7.5v5a3 3 0 0 0 6 0v-5"/>)"},
        {"transition", R"(<rect x="3.5" y="5.5" width="8.5" height="13" rx="1.5"/><path stroke="A" d="M12 5.5h7a1.5 1.5 0 0 1 1.5 1.5v10a1.5 1.5 0 0 1-1.5 1.5h-7"/><path stroke="A" d="M12 5.5 8 18.5"/>)"},
        {"titre", R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/><path stroke="A" d="M8 9h8M12 9v6.5"/>)"},
        {"vignettes", R"(<rect x="4" y="4" width="7" height="7" rx="1.5"/><rect x="13" y="4" width="7" height="7" rx="1.5"/><rect x="4" y="13" width="7" height="7" rx="1.5"/><rect stroke="A" x="13" y="13" width="7" height="7" rx="1.5"/>)"},
        {"liste", R"(<path d="M9 6.5h11M9 12h11M9 17.5h11"/><path stroke="A" d="M4.5 6.5h.01M4.5 12h.01M4.5 17.5h.01"/>)"},
        {"hauteur", R"(<path d="M4 7h16M4 17h16"/><path stroke="A" d="M12 9.5v5M10 11l2-2 2 2M10 13l2 2 2-2"/>)"},
        {"fleche", R"(<path d="M6 3.5v15l4-3.8 2.8 6 2.6-1.2-2.8-5.9 5.4-.3z"/>)"},
        {"rasoir", R"(<path d="M4 15.5 15.5 4l4.5 4.5L8.5 20z"/><path stroke="A" d="M12 3.5v17" stroke-dasharray="2 2.5"/>)"},
        {"decaler", R"(<rect x="3" y="7.5" width="7" height="9" rx="1.2"/><rect x="14" y="7.5" width="7" height="9" rx="1.2"/><path stroke="A" d="M11.5 12h5M15 10l2 2-2 2"/>)"},
        {"coupe_roulante", R"(<rect x="3" y="7.5" width="8" height="9" rx="1.2"/><rect x="13" y="7.5" width="8" height="9" rx="1.2"/><path stroke="A" d="M12 4.5v15M9.5 3.5 12 5.5l2.5-2M9.5 20.5 12 18.5l2.5 2"/>)"},
        {"contenu", R"(<rect x="6.5" y="6.5" width="11" height="11" rx="1.2"/><path stroke="A" d="M2.5 12h4M17.5 12h4M4.5 10l-2 2 2 2M19.5 10l2 2-2 2"/><path d="M9.5 9.5v5M14.5 9.5v5"/>)"},
        {"suite", R"(<path d="M5 4.5v15"/><rect x="8" y="6" width="5.5" height="5" rx="1"/><rect x="15" y="13" width="5.5" height="5" rx="1"/><path stroke="A" d="M8 15.5h4.5M10.5 13.5l2 2-2 2"/>)"},
        {"cadenas", R"(<rect x="5" y="10.5" width="14" height="10" rx="2"/><path d="M8 10.5V7.5a4 4 0 0 1 8 0v3"/><path stroke="A" d="M12 14.5v2.5"/>)"},
        {"cadenas_ouvert", R"(<rect x="5" y="10.5" width="14" height="10" rx="2"/><path d="M8 10.5V7.5a4 4 0 0 1 7.6-1.7"/>)"},
        {"ligne_temps", R"(<path d="M3.5 6.5h17M3.5 17.5h17"/><rect x="5" y="9" width="7" height="6" rx="1"/><rect x="13.5" y="9" width="5.5" height="6" rx="1"/><path stroke="A" d="M10 3.5v17"/>)"},
    };
    return d;
}

#include "icones_commandes.inc"

QString corpsDe(const QString &nom, int profondeur = 0)
{
    QString c = dessins().value(nom);
    if (c.isEmpty())
        c = commandes().value(nom);
    if (c.startsWith(QLatin1Char('=')) && profondeur < 3)
        return corpsDe(c.mid(1), profondeur + 1);
    return c;
}

QByteArray svg(const QString &nom, const QString &couleur, const QString &accent)
{
    QString corps = corpsDe(nom);
    corps.replace(QStringLiteral("stroke=\"A\""), QStringLiteral("stroke=\"%1\"").arg(accent));
    corps.replace(QStringLiteral("fill=\"A\""), QStringLiteral("fill=\"%1\"").arg(accent));
    corps.replace(QStringLiteral("fill=\"C\""), QStringLiteral("fill=\"%1\"").arg(couleur));
    return QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" "
                          "stroke=\"%1\" stroke-width=\"1.8\" stroke-linecap=\"round\" stroke-linejoin=\"round\">%2</svg>")
        .arg(couleur, corps)
        .toUtf8();
}

} // namespace

QIcon icone(const QString &nom, const QString &couleur, const QString &accent, int taille)
{
    QSvgRenderer rendu(svg(nom, couleur, accent));
    // plusieurs tailles nettes : icônes réglables (Affichage > Taille des icônes), taille de l'interface et
    // mise à l'échelle de Windows peuvent se cumuler
    QIcon ic;
    QList<int> cotes = {16, 18, 20, 22, 24, 28, 32, 36, 40, 44, 48, 56, 64, 72, 84, 96, 108, 128};
    if (!cotes.contains(taille))
        cotes << taille;
    for (int cote : std::as_const(cotes)) {
        QPixmap pm(cote, cote);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        rendu.render(&p, QRectF(0, 0, cote, cote));
        p.end();
        ic.addPixmap(pm);
    }
    return ic;
}

bool existe(const QString &nom)
{
    return !corpsDe(nom).isEmpty();
}

int poserSurCommandes(QObject *fenetre)
{
    int n = 0;
    for (QAction *a : fenetre->findChildren<QAction *>()) {
        const QString id = a->objectName();
        if (id.isEmpty() || a->menu() || (!a->icon().isNull() && !a->property("pixane_icone_cmd").toBool()))
            continue;
        if (!existe(id))
            continue;
        a->setIcon(icone(id));
        a->setIconVisibleInMenu(false); // menus sans icônes, comme avant ; l'icône sert à la barre d'outils
        a->setProperty("pixane_icone_cmd", true);
        ++n;
    }
    return n;
}

QIcon icone(const QString &nom, int taille)
{
    const auto &c = theme::courantes();
    return icone(nom, c.texte, c.accent, taille);
}

} // namespace icones
