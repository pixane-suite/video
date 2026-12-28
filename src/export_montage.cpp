#include "export_montage.h"

#include "moteur.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QUrl>
#include <QXmlStreamWriter>

#include <Mlt.h>

#include <algorithm>
#include <cmath>

namespace exportmontage {
namespace {

struct Cadence {
    int base = 25;
    bool ntsc = false; // 29,97 au lieu de 30
    double ips = 25;
};

Cadence lireCadence(double ips)
{
    Cadence c;
    c.base = std::max(1, int(std::ceil(ips - 1e-3)));
    c.ntsc = std::abs(ips - c.base * 1000.0 / 1001.0) < 0.003;
    if (!c.ntsc)
        c.base = std::max(1, int(std::lround(ips)));
    c.ips = c.ntsc ? c.base * 1000.0 / 1001.0 : c.base;
    return c;
}

// Ce que le XML dit d'un fichier.
struct Fichier {
    QString id;
    Cadence cadence;
    int duree = 0; // dans sa cadence
    int largeur = 0, hauteur = 0, canaux = 0;
    bool image = false;
};

// Passage d'une piste : des clips qui se suivent avec des transitions, ou un clip seul.
struct Groupe {
    QVector<ClipPose> clips;
    QVector<TransitionPose> transitions; // une de moins que de clips
    int debut() const { return clips.first().debut; }
    int fin() const { return clips.last().fin(); }
};

QString adresse(const QString &chemin)
{
    return QStringLiteral("file://localhost/") + QString::fromLatin1(QUrl::toPercentEncoding(QDir::fromNativeSeparators(chemin), "/"));
}

class Ecrivain
{
public:
    Ecrivain(const Moteur &m, const QString &fichierXml, bool calculer)
        : m_m(m), m_calculer(calculer), m_seq(lireCadence(m.ips())), x(&m_plan.xml)
    {
        const QFileInfo f(fichierXml);
        m_nom = f.completeBaseName();
        m_dossier = f.absoluteDir().filePath(m_nom + QObject::tr(" - éléments"));
        m_json = m.versJson(QString());
    }

    Plan ecrire()
    {
        const QVector<TransitionPose> transitions = m_m.transitions();
        QVector<PisteInfo> videos, sons;
        for (const PisteInfo &p : m_m.pistes())
            (p.video ? videos : sons) << p;
        QHash<int, QVector<Groupe>> groupes;
        for (const PisteInfo &p : m_m.pistes())
            groupes.insert(p.id, grouper(p.id, transitions));
        for (const PisteInfo &p : std::as_const(videos)) // la première piste visible qui a des clips : rien dessous
            if (!p.masquee && !groupes[p.id].isEmpty()) {
                m_dessous = p.id;
                break;
            }
        numeroter(videos, sons, groupes);

        x.setAutoFormatting(true);
        x.setAutoFormattingIndent(1);
        x.writeStartDocument();
        x.writeDTD(QStringLiteral("<!DOCTYPE xmeml>"));
        x.writeStartElement("xmeml");
        x.writeAttribute("version", "4");
        x.writeStartElement("sequence");
        x.writeAttribute("id", "sequence-1");
        texte("name", m_nom);
        nombre("duration", m_m.duree());
        rate(m_seq);
        x.writeStartElement("timecode");
        rate(m_seq);
        x.writeTextElement("string", "00:00:00:00");
        nombre("frame", 0);
        x.writeTextElement("displayformat", "NDF");
        x.writeEndElement();
        x.writeStartElement("media");
        x.writeStartElement("video");
        x.writeStartElement("format");
        caracteristiquesImage(m_m.tailleImage().width(), m_m.tailleImage().height(), m_seq);
        x.writeEndElement();
        for (const PisteInfo &p : std::as_const(videos))
            pisteImage(p, groupes[p.id]);
        x.writeEndElement(); // video
        x.writeStartElement("audio");
        nombre("numOutputChannels", 2);
        x.writeStartElement("format");
        caracteristiquesSon();
        x.writeEndElement();
        for (const PisteInfo &p : std::as_const(sons))
            pisteSon(p, groupes[p.id]);
        x.writeEndElement(); // audio
        x.writeEndElement(); // media
        for (const Marqueur &r : m_m.marqueurs()) {
            x.writeStartElement("marker");
            texte("name", r.nom.isEmpty() ? QObject::tr("Marqueur") : r.nom);
            texte("comment", QString());
            nombre("in", r.position);
            nombre("out", -1);
            x.writeEndElement();
        }
        x.writeEndElement(); // sequence
        x.writeEndElement(); // xmeml
        x.writeEndDocument();
        return m_plan;
    }

private:
    void nombre(const char *nom, int v) { x.writeTextElement(QLatin1String(nom), QString::number(v)); }
    void texte(const char *nom, const QString &v) { x.writeTextElement(QLatin1String(nom), v); }

    // ---------- ce qui peut passer tel quel -------------------------------------------------------------------

    // le clip a un fichier lisible ailleurs, à sa vitesse : il peut passer, au besoin sans ses effets
    static bool aUnFichier(const ClipPose &c)
    {
        static const QSet<QString> autres{"json", "svg", "svgz", "gif", "webp", "avif"};
        return !c.estTitre && !c.fusionne() && !c.chemin.isEmpty() && std::abs(c.vitesse - 1) < 1e-6 && !c.inverse && c.figee < 0
               && (c.estSon || !autres.contains(QFileInfo(c.chemin).suffix().toLower()));
    }

    bool fonduSimple(const Fondu &f, int piste) const
    {
        return f.duree <= 0 || f.genre == QLatin1String("transparent") || (f.genre == QLatin1String("noir") && piste == m_dessous);
    }

    bool simple(const ClipPose &c) const
    {
        if (!aUnFichier(c))
            return false;
        if (c.estSon)
            return c.separation.isEmpty() && c.debruitage == 0 && c.canaux == 0 && c.pisteSon == 0 && c.mix.neutre() && m_m.piste(c.piste).son.neutre();
        Effets e = c.effets;
        if (e.anime)
            return false;
        e.opacite = e.zoom = 100;
        e.cadrage.clear();
        e.fusion = 0; // signalé : calculé seul, il serait perdu aussi
        return e.neutres() && fonduSimple(c.ouverture, c.piste) && fonduSimple(c.fermeture, c.piste);
    }

    static bool simple(const TransitionPose &t) { return t.figees == 0 && (t.son || t.genre == QLatin1String("fondu")); }

    bool simple(const Groupe &g) const // sinon calculé d'un bloc : ses transitions sont dans l'image
    {
        return std::all_of(g.clips.cbegin(), g.clips.cend(), [this](const ClipPose &c) { return simple(c); })
               && std::all_of(g.transitions.cbegin(), g.transitions.cend(), [](const TransitionPose &t) { return simple(t); });
    }

    QVector<Groupe> grouper(int piste, const QVector<TransitionPose> &transitions) const
    {
        QVector<ClipPose> l = m_m.clipsDe(piste);
        std::sort(l.begin(), l.end(), [](const ClipPose &a, const ClipPose &b) { return a.debut < b.debut; });
        QVector<Groupe> g;
        for (const ClipPose &c : std::as_const(l)) {
            const TransitionPose *lien = nullptr;
            if (!g.isEmpty())
                for (const TransitionPose &t : transitions)
                    if (t.droite == c.id && t.gauche == g.last().clips.last().id && t.dureeEffective > 0)
                        lien = &t;
            if (lien) {
                g.last().clips << c;
                g.last().transitions << *lien;
            } else {
                g << Groupe{{c}, {}};
            }
        }
        return g;
    }

    // ---------- fichiers --------------------------------------------------------------------------------------

    Fichier &fichier(const QString &chemin)
    {
        if (auto it = m_fichiers.find(chemin); it != m_fichiers.end())
            return *it;
        Fichier f;
        f.id = QStringLiteral("file-%1").arg(m_fichiers.size() + 1);
        f.cadence = m_seq;
        Mlt::Profile profil;
        Mlt::Producer p(profil, chemin.toUtf8().constData());
        if (p.is_valid()) {
            p.probe();
            for (int s = 0; s < p.get_int("meta.media.nb_streams"); ++s) {
                const QByteArray base = "meta.media." + QByteArray::number(s);
                const QByteArray genre = p.get((base + ".stream.type").constData());
                if (genre == "video" && f.largeur == 0) {
                    f.largeur = p.get_int("meta.media.width");
                    f.hauteur = p.get_int("meta.media.height");
                } else if (genre == "audio" && f.canaux == 0) {
                    f.canaux = std::max(1, p.get_int((base + ".codec.channels").constData()));
                }
            }
            const double n = p.get_double("meta.media.frame_rate_num"), d = p.get_double("meta.media.frame_rate_den");
            if (f.largeur > 0 && n > 0 && d > 0 && n / d < 1000)
                f.cadence = lireCadence(n / d);
            f.duree = int(std::lround(p.get_length() / std::max(1.0, profil.fps()) * f.cadence.ips));
        }
        static const QSet<QString> peuLus{"mkv", "webm", "ogv", "ogg", "opus", "flv", "wmv", "ts"};
        if (peuLus.contains(QFileInfo(chemin).suffix().toLower()))
            m_plan.peuLus << QFileInfo(chemin).fileName();
        return *m_fichiers.insert(chemin, f);
    }

    void rate(const Cadence &c)
    {
        x.writeStartElement("rate");
        nombre("timebase", c.base);
        x.writeTextElement("ntsc", c.ntsc ? "TRUE" : "FALSE");
        x.writeEndElement();
    }

    void caracteristiquesImage(int l, int h, const Cadence &c)
    {
        x.writeStartElement("samplecharacteristics");
        rate(c);
        nombre("width", l);
        nombre("height", h);
        x.writeTextElement("anamorphic", "FALSE");
        x.writeTextElement("pixelaspectratio", "square");
        x.writeTextElement("fielddominance", "none");
        x.writeEndElement();
    }

    void caracteristiquesSon()
    {
        x.writeStartElement("samplecharacteristics");
        nombre("depth", 16);
        nombre("samplerate", 48000);
        x.writeEndElement();
    }

    void decrire(const QString &chemin, const Fichier &f) // en entier la première fois, ensuite seulement son numéro
    {
        x.writeStartElement("file");
        x.writeAttribute("id", f.id);
        if (!m_decrits.contains(chemin)) {
            m_decrits.insert(chemin);
            texte("name", QFileInfo(chemin).fileName());
            texte("pathurl", adresse(chemin));
            rate(f.cadence);
            if (!f.image)
                nombre("duration", f.duree);
            x.writeStartElement("media");
            if (f.largeur > 0) {
                x.writeStartElement("video");
                caracteristiquesImage(f.largeur, f.hauteur, f.cadence);
                x.writeEndElement();
            }
            if (f.canaux > 0) {
                x.writeStartElement("audio");
                caracteristiquesSon();
                nombre("channelcount", f.canaux);
                x.writeEndElement();
            }
            x.writeEndElement();
        }
        x.writeEndElement();
    }

    // ---------- éléments calculés -----------------------------------------------------------------------------

    bool calcule(const PisteInfo &p) const { return m_calculer && !(p.video ? p.masquee : p.muette); }

    QString aCalculer(const Groupe &g, bool son, bool transparent)
    {
        const ClipPose &premier = g.clips.first();
        QString nom = premier.nom.isEmpty() ? QFileInfo(premier.chemin).completeBaseName() : premier.nom;
        static const QRegularExpression interdits(QStringLiteral("[\\\\/:*?\"<>|%\\x00-\\x1f]"));
        nom = nom.replace(interdits, QStringLiteral(" ")).simplified().left(60).trimmed();
        while (nom.endsWith(QLatin1Char('.')))
            nom.chop(1);
        if (nom.isEmpty())
            nom = QStringLiteral("Pixane");
        Element e;
        e.son = son;
        e.transparent = transparent;
        e.debut = g.debut();
        e.fin = g.fin() - 1;
        const QString rang = QStringLiteral("%1").arg(m_plan.elements.size() + 1, 3, 10, QLatin1Char('0'));
        e.fichier = QDir(m_dossier).filePath(rang + QStringLiteral(" - ") + nom + (son ? QStringLiteral(".wav") : QStringLiteral(".mov")));
        QSet<int> ids;
        for (const ClipPose &c : g.clips)
            ids.insert(c.id);
        e.montage = m_json;
        auto garder = [&](const QString &cle, auto &&oui) {
            QJsonArray l;
            for (const QJsonValue &v : m_json.value(cle).toArray())
                if (oui(v.toObject()))
                    l.append(v);
            e.montage.insert(cle, l);
        };
        garder(QStringLiteral("clips"), [&](const QJsonObject &o) { return ids.contains(o.value("id").toInt()); });
        garder(QStringLiteral("transitions"), [&](const QJsonObject &o) {
            return ids.contains(o.value("gauche").toInt()) && ids.contains(o.value("droite").toInt());
        });
        e.montage.insert("marqueurs", QJsonArray());
        const double images = g.fin() - g.debut();
        const QSize t = m_m.tailleImage();
        m_plan.octets += son ? qint64(images / m_seq.ips * 48000 * 6)
                             : qint64(images * t.width() * t.height() * (transparent ? 6.0 : 3.6) / 8);
        m_plan.elements << e;
        Fichier f;
        f.id = QStringLiteral("file-%1").arg(m_fichiers.size() + 1);
        f.cadence = m_seq;
        f.duree = int(images);
        if (son) {
            f.canaux = 2;
        } else {
            f.largeur = t.width();
            f.hauteur = t.height();
        }
        m_fichiers.insert(e.fichier, f);
        return e.fichier;
    }

    // ---------- clips -----------------------------------------------------------------------------------------

    // Numéros des clips et leur place, avant d'écrire : les liens (image et son d'un même fichier) les citent.
    struct Place {
        QString id;
        bool son = false;
        int piste = 0, rang = 0; // à partir de 1
    };

    void numeroter(const QVector<PisteInfo> &videos, const QVector<PisteInfo> &sons, const QHash<int, QVector<Groupe>> &groupes)
    {
        for (bool son : {false, true}) {
            int n = 0;
            for (const PisteInfo &p : son ? sons : videos)
                for (int cote = 0; cote < (son ? 2 : 1); ++cote) { // stéréo : deux pistes, gauche et droite
                    ++n;
                    int rang = 0;
                    for (const Groupe &g : groupes.value(p.id)) {
                        if (!simple(g) && calcule(p)) {
                            ++rang; // l'élément calculé prend une place
                            continue;
                        }
                        for (const ClipPose &c : g.clips)
                            if (aUnFichier(c))
                                m_places[c.id] << Place{QStringLiteral("clipitem-%1").arg(++m_numero), son, n, ++rang};
                    }
                }
        }
    }

    void liens(const ClipPose &c)
    {
        QVector<Place> l;
        if (c.lien) {
            for (const ClipPose &d : m_m.clips())
                if (d.lien == c.lien)
                    l += m_places.value(d.id);
        } else {
            l = m_places.value(c.id);
        }
        if (l.size() < 2)
            return;
        for (const Place &p : std::as_const(l)) {
            x.writeStartElement("link");
            texte("linkclipref", p.id);
            x.writeTextElement("mediatype", p.son ? "audio" : "video");
            nombre("trackindex", p.piste);
            nombre("clipindex", p.rang);
            x.writeEndElement();
        }
    }

    // valeurs : image du fichier -> valeur ; une seule = réglage fixe
    void effet(const char *nom, const char *id, const char *genre, bool son, const char *parametre, const char *nomParametre,
               double maxi, const QMap<int, double> &valeurs)
    {
        x.writeStartElement("filter");
        x.writeStartElement("effect");
        x.writeTextElement("name", QLatin1String(nom));
        x.writeTextElement("effectid", QLatin1String(id));
        x.writeTextElement("effectcategory", QLatin1String(genre));
        x.writeTextElement("effecttype", QLatin1String(genre));
        x.writeTextElement("mediatype", son ? "audio" : "video");
        x.writeStartElement("parameter");
        x.writeTextElement("parameterid", QLatin1String(parametre));
        x.writeTextElement("name", QLatin1String(nomParametre));
        nombre("valuemin", 0);
        texte("valuemax", QString::number(maxi));
        texte("value", QString::number(valeurs.first(), 'f', 5));
        if (valeurs.size() > 1)
            for (auto it = valeurs.cbegin(); it != valeurs.cend(); ++it) {
                x.writeStartElement("keyframe");
                nombre("when", it.key());
                texte("value", QString::number(it.value(), 'f', 5));
                x.writeEndElement();
            }
        x.writeEndElement();
        x.writeEndElement();
        x.writeEndElement();
    }

    static double gainFondu(const ClipPose &c, int image) // 0 à 1, image comptée depuis le début du clip
    {
        double g = 1;
        auto un = [&](const Fondu &f, int depuisLeBord) {
            if (f.duree <= 0 || depuisLeBord >= f.duree)
                return;
            const double t = std::max(0.0, double(depuisLeBord) / f.duree);
            g *= !c.estSon || f.courbe == 0 ? t : f.courbe == 1 ? std::sin(t * 1.5707963267948966) : f.courbe == Fondu::DOUCE ? std::pow(std::sin(t * 1.5707963267948966), 2) : t <= 0 ? 0.0 : std::pow(10.0, -50 * (1 - t) / 20);
        };
        un(c.ouverture, image);
        un(c.fermeture, c.duree() - image);
        return g;
    }

    // Opacité (en %) ou volume (en gain) au fil du clip : une valeur s'il ne change pas, sinon des points.
    QMap<int, double> courbe(const ClipPose &c, const Cadence &f) const
    {
        const int d = c.duree();
        QSet<int> points{0};
        auto passage = [&](int a, int b, bool droit) {
            for (int k = 0, n = droit ? 1 : 8; k <= n; ++k)
                points.insert(std::clamp(a + (b - a) * k / n, 0, d));
        };
        if (c.ouverture.duree > 0)
            passage(0, c.ouverture.duree, !c.estSon || c.ouverture.courbe == 0);
        if (c.fermeture.duree > 0)
            passage(d - c.fermeture.duree, d, !c.estSon || c.fermeture.courbe == 0);
        if (c.estSon) // points de volume : droites en décibels, donc courbes en gain
            for (auto it = c.pointsVolume.cbegin(); it != c.pointsVolume.cend() && std::next(it) != c.pointsVolume.cend(); ++it)
                if (std::next(it).key() > c.entree && it.key() < c.entree + d)
                    passage(it.key() - c.entree, std::next(it).key() - c.entree, std::abs(it.value() - std::next(it).value()) < 0.5);
        QMap<int, double> v;
        for (int i : std::as_const(points)) {
            const double base = c.estSon ? std::min(3.98107, std::pow(10.0, c.volumeA(c.entree + std::min(i, d - 1)) / 20)) : c.effets.opacite;
            v.insert(int(std::lround((c.entree + i) / m_m.ips() * f.ips)), base * gainFondu(c, i));
        }
        return v;
    }

    void sourceSon(const Fichier &f, int cote)
    {
        x.writeStartElement("sourcetrack");
        x.writeTextElement("mediatype", "audio");
        nombre("trackindex", f.canaux == 1 ? 1 : cote + 1);
        x.writeEndElement();
    }

    void ecrireClip(const ClipPose &c, const TransitionPose *avant, const TransitionPose *apres, int cote)
    {
        const QString chemin = QDir::fromNativeSeparators(c.chemin);
        Fichier &f = fichier(chemin);
        if (c.estImage) {
            f.image = true;
            f.cadence = m_seq;
        }
        // avec une transition, le passage utilisé va jusqu'au bout de celle-ci
        const int plusAvant = avant ? avant->coupe - avant->debut : 0;
        const int plusApres = apres ? apres->debut + apres->dureeEffective - apres->coupe : 0;
        auto dansFichier = [&](int image) { return int(std::lround(image / m_m.ips() * f.cadence.ips)); };
        x.writeStartElement("clipitem");
        x.writeAttribute("id", m_places.value(c.id).value(cote).id);
        texte("name", c.nom.isEmpty() ? QFileInfo(chemin).fileName() : c.nom);
        x.writeTextElement("enabled", c.actif ? "TRUE" : "FALSE");
        nombre("duration", dansFichier(c.dureeSource));
        rate(f.cadence);
        nombre("start", avant ? -1 : c.debut);
        nombre("end", apres ? -1 : c.fin());
        nombre("in", dansFichier(c.entree - plusAvant));
        nombre("out", dansFichier(c.sortie + 1 + plusApres));
        decrire(chemin, f);
        if (!c.estSon) {
            x.writeTextElement("compositemode", "normal");
            const QSizeF t = m_m.tailleAffichee(c.chemin);
            if (!t.isEmpty()) { // les autres logiciels posent un fichier à sa taille d'origine : 100 %
                const double h = m_m.tailleImage().height(), l = h * m_m.rapportAffichage();
                const double taille = std::min(l / t.width(), h / t.height()) * m_m.facteurCadrage(c.effets.cadrage, c.chemin)
                                      * c.effets.zoom;
                if (std::abs(taille - 100) > 0.02)
                    effet("Basic Motion", "basic", "motion", false, "scale", "Scale", 1000, {{0, taille}});
            }
            if (const auto v = courbe(c, f.cadence); v.size() > 1 || std::abs(v.first() - 100) > 0.01)
                effet("Opacity", "opacity", "motion", false, "opacity", "opacity", 100, v);
        } else {
            if (const auto v = courbe(c, f.cadence); v.size() > 1 || std::abs(v.first() - 1) > 1e-4)
                effet("Audio Levels", "audiolevels", "audiolevels", true, "level", "Level", 3.98107, v);
            sourceSon(f, cote);
        }
        liens(c);
        x.writeEndElement();
        if (cote == 0)
            ++m_plan.clips;
    }

    void ecrireTransition(const TransitionPose &t)
    {
        x.writeStartElement("transitionitem");
        nombre("start", t.debut);
        nombre("end", t.debut + t.dureeEffective);
        x.writeTextElement("alignment", "center");
        rate(m_seq);
        x.writeStartElement("effect");
        x.writeTextElement("name", t.son ? "Cross Fade (+3dB)" : "Cross Dissolve");
        x.writeTextElement("effectid", t.son ? "KGAudioTransCrossFade3dB" : "Cross Dissolve");
        if (!t.son)
            x.writeTextElement("effectcategory", "Dissolve");
        x.writeTextElement("effecttype", "transition");
        x.writeTextElement("mediatype", t.son ? "audio" : "video");
        x.writeEndElement();
        x.writeEndElement();
    }

    void ecrireElement(const Groupe &g, const QString &chemin, bool transparent, int cote)
    {
        const Fichier f = m_fichiers.value(chemin);
        x.writeStartElement("clipitem");
        x.writeAttribute("id", QStringLiteral("clipitem-%1").arg(++m_numero));
        texte("name", QFileInfo(chemin).completeBaseName());
        x.writeTextElement("enabled", "TRUE");
        nombre("duration", f.duree);
        rate(m_seq);
        nombre("start", g.debut());
        nombre("end", g.fin());
        nombre("in", 0);
        nombre("out", f.duree);
        if (f.largeur > 0)
            x.writeTextElement("alphatype", transparent ? "straight" : "none");
        decrire(chemin, f);
        if (f.largeur == 0)
            sourceSon(f, cote);
        x.writeEndElement();
    }

    // ---------- pistes ----------------------------------------------------------------------------------------

    void ecrireGroupes(const PisteInfo &p, const QVector<Groupe> &groupes, int cote)
    {
        for (const Groupe &g : groupes) {
            if (cote == 0 && p.video)
                for (const ClipPose &c : g.clips)
                    m_plan.fusions += c.effets.fusion > 0;
            const bool telQuel = simple(g);
            if (!telQuel && calcule(p)) {
                const int premier = g.clips.first().id;
                const bool transparent = p.video && p.id != m_dessous;
                if (cote == 0)
                    m_calcules.insert(premier, aCalculer(g, !p.video, transparent));
                ecrireElement(g, m_calcules.value(premier), transparent, cote);
                continue;
            }
            // sans calcul : une transition seulement entre deux clips présents
            auto transition = [&](int k) -> const TransitionPose * {
                return k >= 0 && k < g.transitions.size() && simple(g.transitions[k]) && aUnFichier(g.clips[k])
                               && aUnFichier(g.clips[k + 1]) ? &g.transitions[k] : nullptr;
            };
            for (int i = 0; i < g.clips.size(); ++i) {
                const ClipPose &c = g.clips[i];
                if (!aUnFichier(c)) {
                    m_plan.ecartes += cote == 0;
                    continue;
                }
                m_plan.sansEffets += cote == 0 && !simple(c);
                const TransitionPose *avant = transition(i - 1);
                if (avant)
                    ecrireTransition(*avant);
                ecrireClip(c, avant, transition(i), cote);
            }
        }
    }

    void pisteImage(const PisteInfo &p, const QVector<Groupe> &groupes)
    {
        x.writeStartElement("track");
        ecrireGroupes(p, groupes, 0);
        x.writeTextElement("enabled", p.masquee ? "FALSE" : "TRUE");
        x.writeTextElement("locked", p.verrouillee ? "TRUE" : "FALSE");
        x.writeEndElement();
    }

    void pisteSon(const PisteInfo &p, const QVector<Groupe> &groupes)
    {
        for (int cote = 0; cote < 2; ++cote) {
            x.writeStartElement("track");
            x.writeAttribute("currentExplodedTrackIndex", QString::number(cote));
            x.writeAttribute("totalExplodedTrackCount", "2");
            x.writeAttribute("premiereTrackType", "Stereo");
            ecrireGroupes(p, groupes, cote);
            x.writeTextElement("enabled", p.muette ? "FALSE" : "TRUE");
            x.writeTextElement("locked", p.verrouillee ? "TRUE" : "FALSE");
            nombre("outputchannelindex", cote + 1);
            x.writeEndElement();
        }
    }

    const Moteur &m_m;
    const bool m_calculer;
    const Cadence m_seq;
    Plan m_plan;
    QXmlStreamWriter x;
    QString m_nom, m_dossier;
    QJsonObject m_json;
    int m_dessous = 0, m_numero = 0;
    QHash<QString, Fichier> m_fichiers;
    QSet<QString> m_decrits;
    QHash<int, QVector<Place>> m_places;
    QHash<int, QString> m_calcules; // premier clip du groupe -> fichier
};

} // namespace

Plan preparer(const Moteur &m, const QString &fichierXml, bool calculer)
{
    return Ecrivain(m, fichierXml, calculer).ecrire();
}

bool calculer(const Element &e, const std::function<bool(double)> &avance, QString *erreur)
{
    if (erreur)
        erreur->clear();
    auto echec = [&](const QString &t) {
        if (erreur)
            *erreur = t;
        return false;
    };
    QTemporaryDir travail;
    const QString mlt = travail.filePath(QStringLiteral("element.mlt"));
    {
        QJsonObject o = e.montage;
        QJsonArray pistes = o.value("pistes").toArray();
        for (int i = 0; i < pistes.size(); ++i) {
            QJsonObject p = pistes[i].toObject();
            p.insert("masquee", false);
            p.insert("muette", false);
            p.insert("angle", 0);
            pistes[i] = p;
        }
        o.insert("pistes", pistes);
        Moteur m;
        QStringList manquants;
        if (!m.depuisJson(o, QString(), &manquants) || !manquants.isEmpty() || !m.enregistrerMontage(mlt))
            return echec(manquants.isEmpty() ? QObject::tr("Impossible de préparer l'exportation.")
                                             : QObject::tr("Fichier introuvable : %1").arg(manquants.join(QStringLiteral(", "))));
        m.vider();
    }
    if (e.transparent) { // le fond noir du montage devient transparent
        QFile f(mlt);
        if (!f.open(QIODevice::ReadOnly))
            return echec(f.errorString());
        QByteArray t = f.readAll();
        f.close();
        t.replace("<property name=\"resource\">black</property>", "<property name=\"resource\">0x00000000</property>");
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(t) != t.size())
            return echec(f.errorString());
    }
    QDir().mkpath(QFileInfo(e.fichier).absolutePath());
    const QString partiel = e.fichier + QStringLiteral(".part");
    QStringList a{mlt, partiel, QStringLiteral("morceau_debut=%1").arg(e.debut), QStringLiteral("morceau_fin=%1").arg(e.fin)};
    if (e.son)
        a << "f=wav" << "vn=1" << "acodec=pcm_s24le";
    else if (e.transparent)
        a << "f=mov" << "an=1" << "vcodec=prores_ks" << "vprofile=4" << "vtag=ap4h" << "pix_fmt=yuva444p10le" << "mlt_image_format=rgba";
    else
        a << "f=mov" << "an=1" << "vcodec=prores_ks" << "vprofile=3" << "vtag=apch" << "pix_fmt=yuv422p10le";
    QProcess p;
    p.start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"), a);
    if (!p.waitForStarted(10000))
        return echec(QObject::tr("Le programme d'exportation (pixane-export.exe) est introuvable."));
    bool arrete = false;
    while (p.state() != QProcess::NotRunning) {
        p.waitForFinished(50);
        double part = -1;
        while (p.canReadLine()) {
            const QList<QByteArray> l = p.readLine().trimmed().split(' ');
            if (l.size() == 3 && l[0] == "progression" && l[2].toInt() > 0)
                part = l[1].toDouble() / l[2].toDouble();
        }
        p.readAllStandardError();
        if (avance && !arrete && !avance(part)) {
            arrete = true;
            p.kill();
        }
    }
    const QString nom = QFileInfo(e.fichier).fileName();
    if (arrete || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
        QFile::remove(partiel);
        return echec(arrete ? QString() : QObject::tr("Le calcul de « %1 » a échoué.").arg(nom));
    }
    QFile::remove(e.fichier);
    if (!QFile::rename(partiel, e.fichier)) {
        QFile::remove(partiel);
        return echec(QObject::tr("Impossible d'écrire « %1 ».").arg(nom));
    }
    return true;
}

} // namespace exportmontage
