#include "tutos_captures.h"

#include "dialogue_ajout51.h"

#include "autres_logiciels.h"
#include "carte_proprietes.h"
#include "dialogue_texte.h"
#include "exportation.h"
#include "fenetre.h"
#include "langue.h"
#include "ligne_temps.h"
#include "medias.h"
#include "moteur.h"
#include "ondes.h"
#include "texte_efface.h"
#include "separation.h"
#include "spectres.h"
#include "vignettes.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include "titre_panneau.h"
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <functional>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace tutoscaptures {

namespace {

const QColor REPERE(0xE9, 0x1E, 0x8C); // rose vif : se voit sur le clair, le sombre, les vidéos et les clips

// Texte français du logiciel -> texte affiché (le traducteur ignore le contexte).
QString trad(const QString &fr)
{
    return QCoreApplication::translate("tuto", fr.toUtf8().constData());
}

QString sansEt(QString t)
{
    return t.remove(QLatin1Char('&'));
}

// Une valeur du scénario : texte simple, ou {"fr": …, "en": …} pour ce qui est tapé par l'utilisateur.
QString texteDe(const QJsonValue &v)
{
    return v.isObject() ? v.toObject().value(langue::actuelle()).toString() : v.toString();
}

struct Menu {
    QMenu *menu;
    QRect place; // dans l'image
};

class Joueur : public QObject
{
public:
    Joueur(Fenetre *f, const QString &scenario, const QString &sortie)
        : QObject(f)
        , m_f(f)
        , m_sortie(sortie)
        , m_moteur(f->findChild<Moteur *>())
        , m_ligne(f->findChild<LigneTemps *>())
        , m_medias(f->findChild<Medias *>())
    {
        QDir().mkpath(sortie);
        QFile fichier(scenario);
        if (!fichier.open(QIODevice::ReadOnly)) {
            erreur(QStringLiteral("scénario illisible : ") + scenario);
            return;
        }
        QJsonParseError e;
        m_etapes = QJsonDocument::fromJson(fichier.readAll(), &e).array();
        if (e.error != QJsonParseError::NoError)
            erreur(QStringLiteral("json : %1 (position %2)").arg(e.errorString()).arg(e.offset));
    }

    void suivante()
    {
        if (m_i >= m_etapes.size() || m_erreurs > 0) {
            std::printf("%s : %lld etape(s), %d erreur(s)\n", m_erreurs ? "ECHEC" : "OK", qlonglong(m_i), m_erreurs);
            std::fflush(stdout);
            const int code = m_erreurs ? 1 : 0;
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible())
                    d->reject();
            // comme à la fermeture normale (Fenetre::closeEvent) : sinon plantage si un calcul est en cours
            Ondes::instance().arreter();
            Spectres::instance().arreter();
            Separations::instance().arreter();
            Vignettes::instance().arreter();
            if (auto *file = m_f->findChild<FileTextes *>())
                file->toutArreter();
            m_moteur->pause();
            QTimer::singleShot(300, qApp, [code] { QCoreApplication::exit(code); });
            return;
        }
        const int attente = jouer(m_etapes[m_i].toObject());
        if (attente >= 0)
            ++m_i; // sinon pas fini : la même étape est relancée
        QTimer::singleShot(attente < 0 ? 300 : attente, this, [this] { suivante(); });
    }

private:
    void erreur(const QString &t)
    {
        ++m_erreurs;
        std::fprintf(stderr, "etape %lld : %s\n", qlonglong(m_i) + 1, t.toUtf8().constData());
        std::fflush(stderr);
    }

    // Joue une étape ; renvoie l'attente (ms) avant la suivante, ou -1 pour rejouer la même.
    int jouer(const QJsonObject &o)
    {
        const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
        auto images = [ips](const QJsonValue &v) { return int(std::lround(v.toDouble() * ips)); };
        if (o.contains("pause"))
            return o["pause"].toInt();
        if (o.contains("importer")) {
            QStringList l;
            for (const QJsonValue &v : o["importer"].toArray())
                l << fichier(v.toString());
            if (m_medias->importer(l))
                erreur(QStringLiteral("média refusé"));
            return 1500;
        }
        if (o.contains("autres")) { // fichiers d'autres logiciels : le message qui dit pourquoi et quoi faire
            QStringList l;
            for (const QJsonValue &v : o["autres"].toArray())
                l << fichier(texteDe(v));
            autres_logiciels::trier(m_f, l);
            return 900;
        }
        if (o.contains("ajout51")) { // vidéos dans la fenêtre « Ajouter un 5.1 à des vidéos finies » ouverte
            QStringList l;
            for (const QJsonValue &v : o["ajout51"].toArray())
                l << fichier(texteDe(v));
            if (auto *d = m_f->findChild<DialogueAjout51 *>(); !d || d->ajouter(l) != l.size())
                erreur(QStringLiteral("vidéo refusée (5.1)"));
            return 900;
        }
        if (o.contains("poser")) { // un fichier ; "piste" et "debut" (secondes), sinon à la fin de V1
            const QString f = fichier(o["poser"].toString());
            const QString c = o["cadrage"].toString();
            const int id = o.contains("debut")
                               ? m_moteur->poser(f, images(o["debut"]), piste(o["piste"].toString("V1")), c)
                               : m_moteur->ajouterALaFin(f, c);
            if (!id)
                erreur(QStringLiteral("clip non posé"));
            return 800;
        }
        if (o.contains("tete")) {
            m_moteur->allerA(images(o["tete"]));
            return 700;
        }
        if (o.contains("choisir")) { // "V1:0" (1er clip de V1), "transition:0", ou "" (rien)
            const QString c = o["choisir"].toString();
            if (c.startsWith(QLatin1String("transition:"))) {
                const auto t = m_moteur->transitions();
                const int n = c.section(QLatin1Char(':'), 1).toInt();
                if (n >= t.size())
                    erreur(QStringLiteral("pas de ") + c);
                else
                    m_ligne->choisirTransition(t[n].id);
            } else if (c.isEmpty()) {
                m_ligne->choisir(0);
            } else if (const int id = clip(c)) {
                m_ligne->choisir(id);
            }
            return 500;
        }
        if (o.contains("choisir_piste")) { // tous les clips d'une piste : "V1"
            m_ligne->choisirPiste(piste(o["choisir_piste"].toString()));
            return 500;
        }
        if (o.contains("assistant")) { // action de l'assistant IA : nom de l'outil, "args" ("fr" / "en" : un texte par langue ;
                                       // "clip": "V1:0" donne clip_id)
            QJsonObject args = o["args"].toObject();
            for (const QString &k : args.keys())
                if (const QJsonObject l = args[k].toObject(); l.contains("fr"))
                    args[k] = l[langue::actuelle() == QLatin1String("en") ? "en" : "fr"];
            if (args.contains("clip"))
                args["clip_id"] = clip(args.take("clip").toString());
            if (const QString e = m_f->jouerAssistant(o["assistant"].toString(), args); !e.isEmpty())
                erreur(e);
            return 1000;
        }
        if (o.contains("rogner")) { // "V1:0", "gauche": true / false, "a": secondes
            if (!m_moteur->rogner(clip(o["rogner"].toString()), o["gauche"].toBool(), images(o["a"])))
                erreur(QStringLiteral("rognage refusé"));
            return 600;
        }
        if (o.contains("deplacer")) { // "V2:0", "a": secondes, "piste" facultatif
            if (!m_moteur->deplacer(clip(o["deplacer"].toString()), images(o["a"]),
                                    o.contains("piste") ? piste(o["piste"].toString()) : -1))
                erreur(QStringLiteral("déplacement refusé"));
            return 600;
        }
        if (o.contains("points_volume")) { // "A1:0", "points": [[seconde du montage, dB], …]
            const ClipPose c = m_moteur->clip(clip(o["points_volume"].toString()));
            QMap<int, double> points;
            for (const QJsonValue &v : o["points"].toArray())
                points.insert(c.entree + images(v.toArray()[0]) - c.debut, v.toArray()[1].toDouble());
            if (!m_moteur->reglerVolume(c.id, c.volumeDb, points))
                erreur(QStringLiteral("points refusés"));
            return 600;
        }
        if (o.contains("enlever")) { // clic droit « Enlever un texte (IA) » (1) ou « un élément » (3) : "V1:0"
            const int id = clip(o["enlever"].toString()), mode = o["mode"].toInt(1);
            QTimer::singleShot(0, m_ligne, [ligne = m_ligne, id, mode] { emit ligne->texteDemande(id, mode); });
            return 900;
        }
        if (o.contains("tracer")) { // à la souris sur l'image de « Enlever » : [x0, y0, x1, y1] (parts de la zone)
            auto *d = qobject_cast<DialogueTexte *>(dialogue());
            QWidget *w = d ? static_cast<QWidget *>(d->vue()) : nullptr;
            if (!w) {
                erreur(QStringLiteral("pas de fenêtre « Enlever »"));
                return 0;
            }
            const QJsonArray t = o["tracer"].toArray();
            const QPointF a(t[0].toDouble() * w->width(), t[1].toDouble() * w->height());
            const QPointF b(t[2].toDouble() * w->width(), t[3].toDouble() * w->height());
            for (int k = 0; k < 4; ++k) {
                const QPointF p = k == 0 ? a : k == 1 ? (a + b) / 2 : b;
                QMouseEvent e(k == 0 ? QEvent::MouseButtonPress : k == 3 ? QEvent::MouseButtonRelease : QEvent::MouseMove,
                              p, w->mapToGlobal(p), k == 1 || k == 2 ? Qt::NoButton : Qt::LeftButton,
                              k == 3 ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(w, &e);
            }
            return 800;
        }
        if (o.contains("canal")) { // vraie souris sur un canal d'un clip 5.1 : "A1:0:2:volume" (de "de" à "a" : parts), "A1:0:-1" : la flèche
            const QStringList x = o["canal"].toString().split(QLatin1Char(':'));
            const int id = x.size() >= 3 ? clip(x[0] + QLatin1Char(':') + x[1]) : 0;
            const QRectF k = id ? m_ligne->rectCanalDuClip(id, x[2].toInt(), x.value(3)) : QRectF();
            if (k.isNull()) {
                erreur(QStringLiteral("canal introuvable : ") + o["canal"].toString());
                return 0;
            }
            const double de = o["de"].toDouble(0.5), a = o["a"].toDouble(de);
            for (const auto &[genre, f] : {std::pair{QEvent::MouseButtonPress, de}, std::pair{QEvent::MouseMove, a}, std::pair{QEvent::MouseButtonRelease, a}}) {
                if (genre == QEvent::MouseMove && a == de)
                    continue;
                const QPointF p(k.left() + f * k.width(), k.center().y());
                QMouseEvent e(genre, p, m_ligne->mapToGlobal(p), genre == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              genre == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(m_ligne, &e);
            }
            return 800;
        }
        if (o.contains("angle")) { // multicaméra : la touche 1 à 9 (caméra montrée à partir de la tête de lecture)
            m_moteur->basculerAngle(o["angle"].toInt(), m_moteur->position());
            return 900;
        }
        if (o.contains("verrou")) { // cadenas d'une piste : "A1" (et "ouvrir": true pour l'enlever)
            m_moteur->verrouillerPiste(piste(o["verrou"].toString()), !o["ouvrir"].toBool());
            return 600;
        }
        if (o.contains("son_piste")) { // clic droit sur une piste audio > Égaliseur, compresseur et plugins : "A1"
            const int id = piste(o["son_piste"].toString());
            QTimer::singleShot(0, m_ligne, [ligne = m_ligne, id] { emit ligne->sonPisteDemande(id); });
            return 900;
        }
        if (o.contains("renommer")) { // texte montré à la place du choix d'une liste (nom d'un appareil de l'ordinateur)
            if (auto *c = qobject_cast<QComboBox *>(champ(o["dans"].toString("QComboBox"), o["n"].toInt())))
                c->setItemText(c->currentIndex(), trad(o["renommer"].toString()));
            else
                erreur(QStringLiteral("liste introuvable"));
            return 300;
        }
        if (o.contains("glisser")) { // tirer la souris dans un élément : [x0, y0, x1, y1] (parts), "dans": classe, "n"
            QWidget *w = champ(o["dans"].toString(), o["n"].toInt());
            if (!w) {
                erreur(QStringLiteral("élément introuvable : ") + o["dans"].toString());
                return 0;
            }
            const QJsonArray t = o["glisser"].toArray();
            const QPointF a(t[0].toDouble() * w->width(), t[1].toDouble() * w->height());
            const QPointF b(t[2].toDouble() * w->width(), t[3].toDouble() * w->height());
            const int pas = 8;
            for (int k = 0; k <= pas + 1; ++k) {
                const QPointF p = k > pas ? b : a + (b - a) * (double(k) / pas);
                const QEvent::Type genre = k == 0 ? QEvent::MouseButtonPress
                                           : k > pas ? QEvent::MouseButtonRelease : QEvent::MouseMove;
                QMouseEvent e(genre, p, w->mapToGlobal(p), genre == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              genre == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(w, &e);
            }
            return 800;
        }
        if (o.contains("voix")) { // clic droit « Voix et musique (IA) » : "A1:0", "mode": "sans_voix" ou "voix"
            const int id = clip(o["voix"].toString());
            const QString mode = o["mode"].toString("sans_voix");
            QTimer::singleShot(0, m_ligne, [ligne = m_ligne, id, mode] { emit ligne->separationDemandee(id, mode); });
            return 900;
        }
        if (o.contains("action")) { // raccourci (« Ctrl+K ») ou texte français du menu
            QAction *a = action(o["action"].toString());
            if (!a)
                erreur(QStringLiteral("action inconnue : ") + o["action"].toString());
            else // plus tard : la fenêtre ouverte peut bloquer (exec)
                QTimer::singleShot(0, a, [a] { a->trigger(); });
            return 900;
        }
        if (o.contains("menu")) { // ["&Montage", "Ajouter un titre"] : montrés dans les captures ; [] : fermés
            m_menus.clear();
            QMenu *parent = nullptr;
            for (const QJsonValue &v : o["menu"].toArray()) {
                QAction *a = nullptr;
                for (QAction *b : parent ? parent->actions() : m_f->menuBar()->actions())
                    if (sansEt(b->text()) == sansEt(trad(v.toString())))
                        a = b;
                if (!a || !a->menu()) {
                    erreur(QStringLiteral("menu inconnu : ") + v.toString());
                    break;
                }
                QMenu *m = a->menu();
                QMetaObject::invokeMethod(m, "aboutToShow");
                m->ensurePolished();
                m->resize(m->sizeHint());
                const QPoint p = parent ? m_menus.last().place.topLeft() + parent->actionGeometry(a).topRight()
                                        : m_f->menuBar()->mapTo(m_f, m_f->menuBar()->actionGeometry(a).bottomLeft());
                m_menus.append({m, QRect(p, m->size())});
                parent = m;
            }
            return 200;
        }
        if (o.contains("page")) { // onglet de la fenêtre ouverte (Préférences) : texte français
            const QString t = sansEt(trad(o["page"].toString()));
            for (auto *b : racine()->findChildren<QTabBar *>())
                for (int i = 0; (b->isVisible() || b->parentWidget()->isVisible()) && i < b->count(); ++i)
                    if (sansEt(b->tabText(i)) == t) {
                        b->setCurrentIndex(i);
                        return 500;
                    }
            erreur(QStringLiteral("onglet inconnu : ") + o["page"].toString());
            return 0;
        }
        if (o.contains("onglet")) {
            auto *d = m_f->findChild<QDockWidget *>(o["onglet"].toString());
            if (d) {
                d->show();
                d->raise();
                if (auto *t = qobject_cast<TitrePanneau *>(d->titleBarWidget()))
                    t->replier(o["replie"].toBool());
            } else {
                erreur(QStringLiteral("panneau inconnu : ") + o["onglet"].toString());
            }
            return 500;
        }
        if (o.contains("cle")) { // losange d'image clé du champ donné (« QDoubleSpinBox:9 »)
            const QString c = o["cle"].toString();
            if (auto *b = losange(champ(c.section(QLatin1Char(':'), 0, 0), c.section(QLatin1Char(':'), 1).toInt())))
                QTimer::singleShot(0, b, [b] { b->click(); });
            else
                erreur(QStringLiteral("losange introuvable : ") + c);
            return 700;
        }
        if (o.contains("clic")) { // bouton de la fenêtre ouverte (ou de la fenêtre principale)
            auto *b = bouton(o["clic"].toString());
            if (!b)
                erreur(QStringLiteral("bouton inconnu : ") + o["clic"].toString());
            else
                QTimer::singleShot(0, b, [b] { b->click(); });
            return 700;
        }
        if (o.contains("ligne")) { // choisir une ligne dans une liste
            QListWidget *l = nullptr;
            if (auto *it = ligneListe(o["ligne"].toString(), &l)) {
                if (o.contains("rang")) // "ligne": "" et "rang": 1 : la 2e ligne de la liste
                    it = l->item(std::clamp(o["rang"].toInt(), 0, l->count() - 1));
                l->setCurrentItem(it);
                if (o.contains("cocher")) // case de la ligne (prises de la multicaméra…)
                    it->setCheckState(o["cocher"].toBool() ? Qt::Checked : Qt::Unchecked);
            }
            else if (QTreeWidget *a = nullptr; auto *n = ligneArbre(o["ligne"].toString(), &a)) {
                for (QTreeWidgetItem *p = n->parent(); p; p = p->parent())
                    p->setExpanded(true);
                if (o["deplier"].toBool())
                    n->setExpanded(true);
                a->setCurrentItem(n);
                a->scrollToItem(n);
            } else
                erreur(QStringLiteral("ligne introuvable : ") + o["ligne"].toString());
            return 800;
        }
        if (o.contains("voir")) { // faire défiler le panneau jusqu'à une cible « champ: » ou « bouton: »
            const QString c = o["voir"].toString();
            const QString reste = c.section(QLatin1Char(':'), 1);
            QWidget *w = c.startsWith(QLatin1String("champ:"))
                             ? champ(reste.section(QLatin1Char(':'), 0, 0), reste.section(QLatin1Char(':'), 1).toInt())
                             : static_cast<QWidget *>(bouton(reste));
            for (QWidget *p = w ? w->parentWidget() : nullptr; p; p = p->parentWidget())
                if (auto *zone = qobject_cast<QScrollArea *>(p)) {
                    zone->ensureWidgetVisible(w, 0, o["marge"].toInt(40));
                    return 500;
                }
            erreur(QStringLiteral("rien à faire défiler : ") + c);
            return 0;
        }
        if (o.contains("ecrire")) { // texte à taper ; "dans" : classe du champ, "n" : rang parmi les champs visibles
            const QString t = texteDe(o["ecrire"]);
            QWidget *w = champ(o["dans"].toString("QPlainTextEdit"), o["n"].toInt());
            if (auto *p = qobject_cast<QPlainTextEdit *>(w))
                p->setPlainText(t);
            else if (auto *l = qobject_cast<QLineEdit *>(w))
                l->setText(t);
            else if (auto *s = qobject_cast<QSpinBox *>(w))
                s->setValue(t.toInt());
            else if (auto *d = qobject_cast<QDoubleSpinBox *>(w))
                d->setValue(t.toDouble());
            else if (auto *g = qobject_cast<QSlider *>(w)) // curseur : la valeur
                g->setValue(t.toInt());
            else if (auto *c = qobject_cast<QComboBox *>(w); c && c->findText(trad(t), Qt::MatchStartsWith) >= 0) {
                c->setCurrentIndex(c->findText(trad(t), Qt::MatchStartsWith)); // début du texte de la ligne
                emit c->activated(c->currentIndex()); // certains réglages n'écoutent que le choix à la souris
            }
            else
                erreur(QStringLiteral("champ introuvable"));
            return 900;
        }
        if (o.contains("pixmot")) { // comme si Pixane Motion avait ajouté ce titre au clip envoyé, puis retour dans Pixane Video
            for (const ClipPose &c : m_moteur->clips()) {
                if (c.motion.vide())
                    continue;
                QFile f(c.motion.projet);
                if (!f.open(QIODevice::ReadOnly))
                    break;
                QJsonObject p = QJsonDocument::fromJson(f.readAll()).object();
                f.close();
                QJsonArray comps = p["compositions"].toArray();
                QJsonObject k = comps[0].toObject();
                QJsonArray calques = k["calques"].toArray();
                const double w = k["largeur"].toDouble(), h = k["hauteur"].toDouble();
                calques.prepend(QJsonObject{
                    {"id", "ctitre"}, {"nom", texteDe(o["pixmot"])}, {"genre", "texte"}, {"debut", 0}, {"entree", 0}, {"sortie", k["duree"]},
                    {"etiquette", "#1fb57a"},
                    {"effets", QJsonArray{QJsonObject{{"actif", true}, {"type", "ombre"}, {"params", QJsonObject{
                        {"angle", QJsonArray{135}}, {"couleur", QJsonArray{0, 0, 0}}, {"distance", QJsonArray{12}},
                        {"douceur", QJsonArray{20}}, {"opacite", QJsonArray{70}}}}}}},
                    {"texte", QJsonObject{{"texte", texteDe(o["pixmot"])}, {"police", "Segoe UI"}, {"taille", QJsonArray{h / 7}}, {"gras", true},
                                          {"couleur", "#ffffff"}, {"alignement", 1}, {"interlettre", QJsonArray{0}}}},
                    {"transformation", QJsonObject{{"ancrage", QJsonArray{0, 0}}, {"echelle", QJsonArray{100, 100}}, {"opacite", QJsonArray{100}},
                                                   {"position", QJsonArray{w / 2, h / 2}}, {"rotation", QJsonArray{-6}}}}});
                k["calques"] = calques;
                comps[0] = k;
                p["compositions"] = comps;
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
                    f.write(QJsonDocument(p).toJson());
                f.close();
                emit qApp->applicationStateChanged(Qt::ApplicationActive);
                break;
            }
            return 2500;
        }
        if (o.contains("menu_choisir")) { // ligne du menu du clic droit ouvert (texte français) : Entrée dessus
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *menu = qobject_cast<QMenu *>(w); menu && menu->isVisible() && m_menus.isEmpty())
                    for (QAction *a : menu->actions())
                        if (sansEt(a->text()) == sansEt(trad(texteDe(o["menu_choisir"])))) {
                            menu->setActiveAction(a);
                            QTimer::singleShot(0, menu, [menu] {
                                QKeyEvent e(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                                QApplication::sendEvent(menu, &e);
                            });
                            return 1500;
                        }
            erreur(QStringLiteral("ligne de menu introuvable : ") + o["menu_choisir"].toString());
            return 0;
        }
        if (o.contains("sous_menu")) { // ouvrir ce sous-menu du menu du clic droit (texte français)
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *menu = qobject_cast<QMenu *>(w); menu && menu->isVisible() && m_menus.isEmpty())
                    for (QAction *a : menu->actions())
                        if (a->menu() && sansEt(a->text()) == sansEt(trad(o["sous_menu"].toString()))) {
                            menu->setActiveAction(a);
                            QKeyEvent e(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
                            QApplication::sendEvent(menu, &e);
                            return 800;
                        }
            erreur(QStringLiteral("sous-menu introuvable : ") + o["sous_menu"].toString());
            return 0;
        }
        if (o.contains("clic_droit")) { // menu du clic droit sur un clip de la ligne de temps : "V1:0"
            const QPoint p = cible(QStringLiteral("clip:") + o["clic_droit"].toString()).center().toPoint();
            m_clicDroit = QPoint(p.x() - 60, p.y()); // la fenêtre est hors de l'écran : le menu est dessiné ici
            const QPoint local = m_ligne->mapFrom(m_f, m_clicDroit);
            QTimer::singleShot(0, m_ligne, [ligne = m_ligne, local] { // exec() du menu : après cette étape
                QContextMenuEvent e(QContextMenuEvent::Mouse, local, ligne->mapToGlobal(local));
                QApplication::sendEvent(ligne, &e);
            });
            return 1200;
        }
        if (o.contains("fermer")) {
            bool menuFerme = false;
            for (QWidget *w : QApplication::topLevelWidgets()) // menu du clic droit ouvert
                if (auto *menu = qobject_cast<QMenu *>(w); menu && menu->isVisible() && m_menus.isEmpty()) {
                    menu->close();
                    menuFerme = true;
                }
            if (menuFerme) {
            }
            else if (auto *d = dialogue())
                d->reject();
            return 500;
        }
        if (o.contains("zoom")) { // ligne de temps : "tout" ou facteur
            if (o["zoom"].isString())
                m_ligne->ajusterAuMontage();
            else
                m_ligne->zoomer(o["zoom"].toDouble());
            return 400;
        }
        if (o.contains("taille")) { // de la fenêtre : [largeur, hauteur]
            m_f->resize(o["taille"].toArray()[0].toInt(), o["taille"].toArray()[1].toInt());
            return 800;
        }
        if (o.contains("carte")) { // carte de PROPRIÉTÉS : ouverte comme par un clic (rien si elle l'est déjà)
            const QString id = o["carte"].toString();
            for (QFrame *q : m_f->findChildren<QFrame *>())
                if (auto *k = dynamic_cast<CarteProp *>(q); k && k->id == id && k->isVisible()) {
                    if (!k->ouverte() && k->clic)
                        k->clic();
                    return 500;
                }
            erreur(QStringLiteral("carte inconnue ou cachée : ") + id);
            return 0;
        }
        if (o.contains("cacher")) { // panneau fermé, comme par sa croix
            if (auto *d = m_f->findChild<QDockWidget *>(o["cacher"].toString()))
                d->hide();
            else
                erreur(QStringLiteral("panneau inconnu : ") + o["cacher"].toString());
            return 500;
        }
        if (o.contains("panneau")) { // largeur ou hauteur d'un panneau : "a"
            auto *d = m_f->findChild<QDockWidget *>(o["panneau"].toString());
            if (d)
                m_f->resizeDocks({d}, {o["a"].toInt()},
                                 m_f->dockWidgetArea(d) == Qt::BottomDockWidgetArea ? Qt::Vertical : Qt::Horizontal);
            else
                erreur(QStringLiteral("panneau inconnu : ") + o["panneau"].toString());
            return 500;
        }
        if (o.contains("attendre_calcul")) { // enlever un texte / un élément : jusqu'à la fin du calcul en arrière-plan
            auto *file = m_f->findChild<FileTextes *>();
            if (file && file->plusTard())
                file->remettre(false); // comme « Démarrer », en bas de la fenêtre
            return file && file->restantes() > 0 ? -1 : 3000;
        }
        if (o.contains("attendre_bouton")) // la fin d'un calcul qui montre une fenêtre : ce bouton est là
            return bouton(o["attendre_bouton"].toString()) ? 800 : -1;
        if (o.contains("attendre_fermee")) // la fin d'un calcul : plus de fenêtre ouverte au-dessus
            return dialogue() ? -1 : 1500;
        if (o.contains("attendre_export")) {
            auto *file = m_f->findChild<FileExport *>();
            if (file && file->attendDemarrage())
                file->demarrer(); // comme le bouton « Démarrer »
            return file && file->occupe() ? -1 : 800;
        }
        if (o.contains("capture")) {
            capturer(o);
            return 100;
        }
        erreur(QStringLiteral("commande inconnue : ") + o.keys().join(QLatin1Char(' ')));
        return 0;
    }

    // ------------------------------------------------------------------ retrouver les choses
    QString fichier(const QString &nom) const
    {
        return QDir::fromNativeSeparators(qEnvironmentVariable("PIXANE_TUTO_VIDEOS")) + QLatin1Char('/') + nom;
    }

    int piste(const QString &nom)
    {
        for (const PisteInfo &p : m_moteur->pistes())
            if (p.nom == nom)
                return p.id;
        erreur(QStringLiteral("piste inconnue : ") + nom);
        return 0;
    }

    int clip(const QString &c) // « V1:0 »
    {
        const auto l = m_moteur->clipsDe(piste(c.section(QLatin1Char(':'), 0, 0)));
        const int n = c.section(QLatin1Char(':'), 1).toInt();
        if (n < l.size())
            return l[n].id;
        erreur(QStringLiteral("pas de clip ") + c);
        return 0;
    }

    QAction *action(const QString &t) const
    {
        const QKeySequence touche(t, QKeySequence::PortableText);
        for (QAction *a : m_f->findChildren<QAction *>())
            if (sansEt(a->text()) == sansEt(trad(t)) || a->shortcuts().contains(touche))
                return a;
        return nullptr;
    }

    QDialog *dialogue() const // la fenêtre ouverte au-dessus, s'il y en a une
    {
        if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
            return d;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible())
                return d;
        return nullptr;
    }

    QWidget *racine() const
    {
        if (QWidget *d = dialogue())
            return d;
        return m_f;
    }

    // losange ◇ / ◆ (image clé) sur la même ligne qu'un champ, à sa droite
    QAbstractButton *losange(QWidget *c) const
    {
        if (!c)
            return nullptr;
        const QRect r(c->mapToGlobal(QPoint(0, 0)), c->size());
        QAbstractButton *meilleur = nullptr;
        int ecart = 1 << 30;
        for (auto *b : racine()->findChildren<QToolButton *>()) {
            if (!b->isVisible() || (b->text() != QStringLiteral("◇") && b->text() != QStringLiteral("◆")))
                continue;
            const QRect k(b->mapToGlobal(QPoint(0, 0)), b->size());
            if (std::abs(k.center().y() - r.center().y()) > r.height() / 2 + 4 || k.left() < r.left())
                continue;
            if (k.left() - r.right() < ecart) {
                ecart = k.left() - r.right();
                meilleur = b;
            }
        }
        return meilleur;
    }

    QAbstractButton *bouton(const QString &t) const
    {
        for (auto *b : racine()->findChildren<QAbstractButton *>())
            if (b->isVisible() && sansEt(b->text()) == sansEt(trad(t)))
                return b;
        for (auto *b : racine()->findChildren<QAbstractButton *>()) // bouton sans texte : sa bulle d'aide
            if (b->isVisible() && b->text().isEmpty() && !t.isEmpty() && b->toolTip() == trad(t))
                return b;
        return nullptr;
    }

    // ligne d'un arbre (fenêtre des modèles de titres…) : le texte, ou le texte traduit, au début de la ligne
    QTreeWidgetItem *ligneArbre(const QString &t, QTreeWidget **arbre)
    {
        for (auto *a : racine()->findChildren<QTreeWidget *>()) {
            if (!a->isVisible())
                continue;
            for (QTreeWidgetItemIterator it(a); *it; ++it)
                if ((*it)->text(0).startsWith(t) || (*it)->text(0).startsWith(trad(t))) {
                    *arbre = a;
                    return *it;
                }
        }
        return nullptr;
    }

    QListWidgetItem *ligneListe(const QString &t, QListWidget **liste)
    {
        for (auto *l : racine()->findChildren<QListWidget *>()) {
            if (!l->isVisible())
                continue;
            for (int i = 0; i < l->count(); ++i) // le nom du média, ou le texte traduit (début de la ligne)
                if (l->item(i)->text().startsWith(t) || l->item(i)->text().startsWith(trad(t))) {
                    *liste = l;
                    return l->item(i);
                }
        }
        return nullptr; // message d'erreur chez l'appelant (la ligne peut être dans un arbre)
    }

    QWidget *champ(const QString &classeNom, int n) const
    {
        // « QDoubleSpinBox@Zoom à la fin » : le champ de cette classe sur la ligne nommée ainsi (n ignoré)
        const QString classe = classeNom.section(QLatin1Char('@'), 0, 0);
        if (classeNom.contains(QLatin1Char('@'))) {
            const QString nom = sansEt(trad(classeNom.section(QLatin1Char('@'), 1)));
            for (auto *l : racine()->findChildren<QLabel *>()) {
                if (!l->isVisible() || sansEt(l->text()) != nom)
                    continue;
                for (QWidget *p = l->parentWidget(); p; p = p->parentWidget()) {
                    auto *f = qobject_cast<QFormLayout *>(p->layout());
                    QList<QFormLayout *> formes = p->findChildren<QFormLayout *>();
                    if (f)
                        formes.prepend(f);
                    for (QFormLayout *forme : formes) {
                        int ligne = -1;
                        QFormLayout::ItemRole role;
                        forme->getWidgetPosition(l, &ligne, &role);
                        if (ligne < 0)
                            continue;
                        QLayoutItem *it = forme->itemAt(ligne, QFormLayout::FieldRole);
                        QWidget *w = it ? it->widget() : nullptr;
                        if (!w && it && it->layout())
                            for (int i = 0; i < it->layout()->count() && !w; ++i)
                                if (QWidget *x = it->layout()->itemAt(i)->widget(); x && x->inherits(classe.toLatin1().constData()))
                                    w = x;
                        if (w && w->inherits(classe.toLatin1().constData()))
                            return w;
                        for (auto *x : w ? w->findChildren<QWidget *>() : QList<QWidget *>())
                            if (x->isVisible() && x->inherits(classe.toLatin1().constData()))
                                return x;
                    }
                    break;
                }
            }
            return nullptr;
        }
        for (auto *w : racine()->findChildren<QWidget *>())
            if (w->isVisible() && w->inherits(classe.toLatin1().constData())
                && !(classe == QLatin1String("QLineEdit") && qobject_cast<QAbstractSpinBox *>(w->parentWidget()))
                && n-- == 0)
                return w;
        return nullptr;
    }

    // Où se trouve une cible, dans l'image de « racine() » (liste des genres : outils/tutos/LISEZMOI.md).
    QRectF cible(const QString &c)
    {
        const QString genre = c.section(QLatin1Char(':'), 0, 0);
        const QString reste = c.section(QLatin1Char(':'), 1);
        QWidget *r = racine();
        auto de = [&](QWidget *w, const QRectF &rect) { return rect.translated(w->mapTo(r, QPoint(0, 0))); };
        auto entier = [&](QWidget *w) { return de(w, QRectF(w->rect())); };
        if (genre == QLatin1String("dock")) {
            if (auto *d = m_f->findChild<QDockWidget *>(reste))
                return entier(d);
        } else if (genre == QLatin1String("onglet")) {
            for (auto *b : r->findChildren<QTabBar *>())
                for (int i = 0; b->isVisible() && i < b->count(); ++i)
                    if (sansEt(b->tabText(i)) == sansEt(trad(reste)))
                        return de(b, QRectF(b->tabRect(i)));
        } else if (genre == QLatin1String("action")) {
            if (auto *a = action(reste))
                for (auto *t : m_f->findChildren<QToolBar *>())
                    if (QWidget *w = t->widgetForAction(a))
                        return entier(w);
        } else if (genre == QLatin1String("bouton")) {
            if (auto *b = bouton(reste))
                return entier(b);
        } else if (genre == QLatin1String("ligne")) {
            QListWidget *l = nullptr;
            if (auto *it = ligneListe(reste, &l))
                return de(l->viewport(), QRectF(l->visualItemRect(it)));
            QTreeWidget *a = nullptr;
            if (auto *n = ligneArbre(reste, &a))
                return de(a->viewport(), QRectF(a->visualItemRect(n)));
            erreur(QStringLiteral("ligne introuvable : ") + reste);
        } else if (genre == QLatin1String("cle")) { // losange d'image clé d'un champ : « cle:QDoubleSpinBox:9 »
            if (auto *b = losange(champ(reste.section(QLatin1Char(':'), 0, 0), reste.section(QLatin1Char(':'), 1).toInt())))
                return entier(b);
        } else if (genre == QLatin1String("champ")) {
            if (auto *w = champ(reste.section(QLatin1Char(':'), 0, 0), reste.section(QLatin1Char(':'), 1).toInt()))
                return entier(w);
        } else if (genre == QLatin1String("objet")) { // nom donné dans le code (setObjectName)
            if (auto *w = r->findChild<QWidget *>(reste); w && w->isVisible())
                return entier(w);
            for (auto *w : r->findChildren<QWidget *>())    // son nom sert déjà au style : propriété « cible »
                if (w->isVisible() && w->property("cible").toString() == reste)
                    return entier(w);
        } else if (genre == QLatin1String("classe")) {
            for (auto *w : r->findChildren<QWidget *>())
                if (w->isVisible() && w->inherits(reste.toLatin1().constData()))
                    return entier(w);
        } else if (genre == QLatin1String("clip")) {
            if (const int id = clip(reste))
                return de(m_ligne, m_ligne->rectDuClip(id));
        } else if (genre == QLatin1String("canal")) { // canal d'un clip 5.1 : « canal:A1:0:2:volume » ; -1 : la flèche
            const QStringList x = reste.split(QLatin1Char(':'));
            if (const int id = x.size() >= 3 ? clip(x[0] + QLatin1Char(':') + x[1]) : 0)
                if (const QRectF k = m_ligne->rectCanalDuClip(id, x[2].toInt(), x.value(3)); !k.isNull())
                    return de(m_ligne, k);
        } else if (genre == QLatin1String("coupe")) {
            if (const int id = clip(reste)) {
                const QRectF k = m_ligne->rectDuClip(id);
                return de(m_ligne, QRectF(k.right() - 14, k.top(), 30, k.height()));
            }
        } else if (genre == QLatin1String("transition")) {
            const auto t = m_moteur->transitions();
            if (reste.toInt() < t.size())
                return de(m_ligne, m_ligne->rectDeTransition(t[reste.toInt()].id));
        } else if (genre == QLatin1String("tete")) {
            return de(m_ligne, m_ligne->rectTete());
        } else if (genre == QLatin1String("menu")) {
            for (QAction *a : m_f->menuBar()->actions())
                if (sansEt(a->text()) == sansEt(trad(reste)))
                    return de(m_f->menuBar(), QRectF(m_f->menuBar()->actionGeometry(a)));
        } else if (genre == QLatin1String("element")) {
            for (int i = int(m_menus.size()) - 1; i >= 0; --i)
                for (QAction *a : m_menus[i].menu->actions())
                    if (sansEt(a->text()) == sansEt(trad(reste)))
                        return QRectF(m_menus[i].menu->actionGeometry(a)).translated(m_menus[i].place.topLeft());
        }
        erreur(QStringLiteral("cible introuvable : ") + c);
        return {};
    }

    // ------------------------------------------------------------------ l'image
    static void pastille(QPainter &p, const QPointF &centre, const QString &n)
    {
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(REPERE);
        p.drawEllipse(centre, 14, 14);
        QFont f = p.font();
        f.setPixelSize(17);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(centre.x() - 14, centre.y() - 14, 28, 28), Qt::AlignCenter, n);
    }

    static void fleche(QPainter &p, const QPointF &a, const QPointF &b)
    {
        const double angle = std::atan2(b.y() - a.y(), b.x() - a.x());
        const QPointF recul(std::cos(angle) * 14, std::sin(angle) * 14);
        QPolygonF pointe;
        pointe << b << b - QPointF(std::cos(angle - 0.42) * 22, std::sin(angle - 0.42) * 22)
               << b - QPointF(std::cos(angle + 0.42) * 22, std::sin(angle + 0.42) * 22);
        for (const auto &[couleur, trait] : {std::pair{QColor(Qt::white), 8.0}, std::pair{REPERE, 5.0}}) {
            p.setBrush(couleur);
            p.setPen(QPen(couleur, trait, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(a, b - recul);
            p.setPen(QPen(couleur, trait - 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolygon(pointe);
        }
    }

    // "zone" : cibles à garder (tout sinon), "marge" ; "marques" : [{"cible": …, "n": "1"}] ;
    // "fleches" : [["ligne:…", "clip:V1:0"]]
    void capturer(const QJsonObject &o)
    {
        QWidget *r = racine();
        if (o.contains("fenetre")) // fenêtre d'outil à part (panneau des caméras…), par sa classe
            for (QWidget *w : QApplication::topLevelWidgets())
                if (w->isVisible() && w->inherits(o["fenetre"].toString().toLatin1().constData()))
                    r = w;
        QPixmap pm = r->grab();
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        if (r == m_f) {
            for (const Menu &m : m_menus)
                p.drawPixmap(m.place.topLeft(), m.menu->grab());
            QList<QMenu *> ouverts; // menu du clic droit et ses sous-menus
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *menu = qobject_cast<QMenu *>(w); menu && menu->isVisible() && !m_menus.size())
                    ouverts << menu;
            std::function<void(QMenu *, QPoint)> dessiner = [&](QMenu *menu, QPoint coin) {
                coin = QPoint(std::max(0, std::min(coin.x(), m_f->width() - menu->width())), std::max(0, std::min(coin.y(), m_f->height() - menu->height())));
                p.drawPixmap(coin, menu->grab());
                for (QAction *a : menu->actions())
                    if (a->menu() && ouverts.contains(a->menu())) {
                        const bool place = coin.x() + menu->width() + a->menu()->width() <= m_f->width(); // sinon à gauche
                        dessiner(a->menu(), coin + QPoint(place ? menu->width() - 4 : 4 - a->menu()->width(), menu->actionGeometry(a).top() - 4));
                    }
            };
            for (QMenu *menu : std::as_const(ouverts))
                if (std::none_of(ouverts.cbegin(), ouverts.cend(), [menu](QMenu *x) { return x->actions().contains(menu->menuAction()); }))
                    dessiner(menu, m_clicDroit);
        }
        const QRectF bord = QRectF(r->rect()).adjusted(3, 3, -3, -3);
        for (const QJsonValue &v : o["marques"].toArray()) {
            const QRectF c = cible(v.toObject()["cible"].toString()).adjusted(-3, -3, 3, 3) & bord;
            p.setBrush(Qt::NoBrush);
            for (const auto &[couleur, trait] : {std::pair{QColor(255, 255, 255, 200), 6.0}, std::pair{REPERE, 3.5}}) {
                p.setPen(QPen(couleur, trait));
                p.drawRoundedRect(c, 6, 6);
            }
        }
        for (const QJsonValue &v : o["fleches"].toArray())
            fleche(p, cible(v.toArray()[0].toString()).center(), cible(v.toArray()[1].toString()).center());
        for (const QJsonValue &v : o["marques"].toArray()) // les numéros au-dessus de tout
            if (const QString n = v.toObject()["n"].toString(); !n.isEmpty()) {
                const QRectF c = cible(v.toObject()["cible"].toString()) & bord;
                pastille(p, QPointF(std::max(19.0, c.left()), std::max(19.0, c.top())), n);
            }
        p.end();
        QRectF zone;
        for (const QJsonValue &v : o["zone"].toArray())
            zone |= cible(v.toString());
        QPixmap fin = pm;
        if (!zone.isEmpty()) {
            const double marge = o["marge"].toDouble(20);
            const QRectF z = zone.adjusted(-marge, -marge, marge, marge) & QRectF(r->rect());
            const double e = pm.devicePixelRatio();
            fin = pm.copy(QRectF(z.topLeft() * e, z.size() * e).toAlignedRect());
        }
        const QString f = m_sortie + QLatin1Char('/') + o["capture"].toString() + QStringLiteral(".webp");
        if (!fin.save(f, "WEBP", 88))
            erreur(QStringLiteral("image non écrite : ") + f);
        else
            std::printf("%s %dx%d\n", f.toUtf8().constData(), fin.width(), fin.height());
    }

    Fenetre *m_f;
    QPoint m_clicDroit; // où le menu du clic droit est montré dans les captures
    QString m_sortie;
    Moteur *m_moteur;
    LigneTemps *m_ligne;
    Medias *m_medias;
    QJsonArray m_etapes;
    QList<Menu> m_menus;
    qsizetype m_i = 0;
    int m_erreurs = 0;
};

} // namespace

bool demande()
{
    return qEnvironmentVariableIsSet("PIXANE_TUTO") && qEnvironmentVariableIsSet("PIXANE_TUTO_SORTIE")
           && !qEnvironmentVariableIsEmpty("PIXANE_REGLAGES");
}

void preparer(Fenetre *f)
{
    f->setAttribute(Qt::WA_ShowWithoutActivating);
}

void jouer(Fenetre *f)
{
    auto *j = new Joueur(f, qEnvironmentVariable("PIXANE_TUTO"), qEnvironmentVariable("PIXANE_TUTO_SORTIE"));
    QTimer::singleShot(1500, j, [j] { j->suivante(); });
}

} // namespace tutoscaptures
