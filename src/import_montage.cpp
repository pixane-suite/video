#include "import_montage.h"

#include "moteur.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QTextStream>
#include <QUrl>
#include <QXmlStreamReader>

#include <Mlt.h>

#include <algorithm>
#include <functional>
#include <cmath>
#include <memory>

namespace importation {
namespace {

// ---------- outils ---------------------------------------------------------------------------------------------

// Petit arbre XML (lu avec QXmlStreamReader : pas besoin du module Qt Xml).
struct Noeud {
    QString nom, texte;
    QHash<QString, QString> attributs;
    std::vector<std::unique_ptr<Noeud>> enfants;
    const Noeud *enfant(const QString &n) const
    {
        for (const auto &e : enfants)
            if (e->nom == n)
                return e.get();
        return nullptr;
    }
    QString valeur(const QString &n) const
    {
        const Noeud *e = enfant(n);
        return e ? e->texte.trimmed() : QString();
    }
    std::vector<const Noeud *> tous(const QString &n) const
    {
        std::vector<const Noeud *> l;
        for (const auto &e : enfants)
            if (e->nom == n)
                l.push_back(e.get());
        return l;
    }
    const Noeud *chercher(const QString &n) const // premier descendant de ce nom
    {
        for (const auto &e : enfants) {
            if (e->nom == n)
                return e.get();
            if (const Noeud *x = e->chercher(n))
                return x;
        }
        return nullptr;
    }
};

std::unique_ptr<Noeud> lireXml(QIODevice &f)
{
    QXmlStreamReader x(&f);
    auto racine = std::make_unique<Noeud>();
    std::vector<Noeud *> pile{racine.get()};
    while (!x.atEnd()) {
        x.readNext();
        if (x.isStartElement()) {
            auto n = std::make_unique<Noeud>();
            n->nom = x.name().toString();
            for (const auto &a : x.attributes())
                n->attributs.insert(a.name().toString(), a.value().toString());
            Noeud *brut = n.get();
            pile.back()->enfants.push_back(std::move(n));
            pile.push_back(brut);
        } else if (x.isEndElement()) {
            if (pile.size() > 1)
                pile.pop_back();
        } else if (x.isCharacters()) {
            pile.back()->texte += x.text();
        }
    }
    if (x.hasError())
        return nullptr;
    return racine;
}

// Cadence (images / s) d'un élément <rate> : timebase, ntsc = 29,97 au lieu de 30.
double cadence(const Noeud *rate, double defaut)
{
    if (!rate)
        return defaut;
    const double base = rate->valeur("timebase").toDouble();
    if (base <= 0)
        return defaut;
    return rate->valeur("ntsc").compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0 ? base * 1000.0 / 1001.0
                                                                                          : base;
}

// Chemin d'un fichier à partir d'une adresse « file://localhost/D%3a/… ».
QString cheminDeUrl(QString url)
{
    for (const char *debut : {"file://localhost/", "file:///", "file://"})
        if (url.startsWith(QLatin1String(debut), Qt::CaseInsensitive)) {
            url = url.mid(int(qstrlen(debut)));
            break;
        }
    url = QUrl::fromPercentEncoding(url.toUtf8());
    if (url.size() > 2 && url[0] == QLatin1Char('/') && url[2] == QLatin1Char(':'))
        url = url.mid(1); // « /D:/… »
    return QDir::cleanPath(url);
}

// Retrouve un fichier : à son chemin, sinon par son nom à côté du montage importé, dans MÉDIAS, ou dans les
// dossiers de MÉDIAS.
class Chercheur
{
public:
    Chercheur(const QString &dossierMontage, const QStringList &medias)
        : m_dossier(dossierMontage), m_medias(medias)
    {
    }
    QString trouver(const QString &chemin, const QString &nom)
    {
        if (!chemin.isEmpty() && QFileInfo::exists(chemin))
            return chemin;
        QString n = nom.isEmpty() ? QFileInfo(chemin).fileName() : nom;
        if (n.isEmpty())
            return {};
        if (m_trouves.contains(n.toLower()))
            return m_trouves.value(n.toLower());
        QString r;
        auto pareil = [&n](const QString &fichier) {
            const QFileInfo f(fichier);
            return f.fileName().compare(n, Qt::CaseInsensitive) == 0
                   || f.completeBaseName().compare(n, Qt::CaseInsensitive) == 0;
        };
        for (const QString &m : m_medias)
            if (pareil(m)) {
                r = m;
                break;
            }
        if (r.isEmpty()) {
            QStringList dossiers{m_dossier};
            for (const QString &m : m_medias)
                if (!dossiers.contains(QFileInfo(m).absolutePath()))
                    dossiers << QFileInfo(m).absolutePath();
            for (const QString &d : std::as_const(dossiers)) {
                QDirIterator it(d, QDir::Files, QDirIterator::Subdirectories);
                int vus = 0;
                while (it.hasNext() && vus++ < 5000) {
                    const QString f = it.next();
                    if (pareil(f)) {
                        r = f;
                        break;
                    }
                }
                if (!r.isEmpty())
                    break;
            }
        }
        m_trouves.insert(n.toLower(), r);
        return r;
    }

private:
    QString m_dossier;
    QStringList m_medias;
    QHash<QString, QString> m_trouves;
};

// Le fichier a-t-il une image (vidéo) ? Son d'une vidéo : il suit déjà son image, on ne le pose pas à part.
bool aUneImage(const QString &chemin)
{
    static QHash<QString, bool> deja;
    if (auto it = deja.constFind(chemin); it != deja.cend())
        return *it;
    static const QStringList sons{"mp3", "wav", "flac", "aac", "m4a", "ogg", "oga", "opus", "wma", "aif", "aiff", "ac3", "eac3", "dts"};
    bool image = false;
    if (!sons.contains(QFileInfo(chemin).suffix().toLower())) {
        Mlt::Profile profil;
        Mlt::Producer p(profil, chemin.toUtf8().constData());
        for (int s = 0; p.is_valid() && s < p.get_int("meta.media.nb_streams"); ++s)
            image = image || QByteArray(p.get(QStringLiteral("meta.media.%1.stream.type").arg(s).toLatin1())) == "video";
    }
    deja.insert(chemin, image);
    return image;
}

// Un morceau à poser.
struct Morceau {
    QString chemin;
    bool son = false;      // sur une piste audio
    int piste = 0;         // rang dans son genre (0 = V1 / A1)
    double debut = 0, fin = 0;            // secondes, sur la ligne de temps importée
    double entree = 0;                    // secondes, dans le fichier
    double fonduAvant = 0;                // fondu enchaîné avec le morceau précédent (secondes)
};

// Pistes nécessaires, puis les morceaux (dans l'ordre), puis les fondus enchaînés.
void poser(std::vector<Morceau> morceaux, Moteur &m, int position, Resultat &r)
{
    std::sort(morceaux.begin(), morceaux.end(), [](const Morceau &a, const Morceau &b) {
        return a.son != b.son ? !a.son : a.piste != b.piste ? a.piste < b.piste : a.debut < b.debut;
    });
    // le montage vide prend la taille et la cadence de la première vidéo
    for (const Morceau &x : morceaux)
        if (!x.son) {
            m.fixerProfil(x.chemin);
            break;
        }
    const double ips = m.ips() > 0 ? m.ips() : 25;
    auto images = [ips](double s) { return int(std::lround(s * ips)); };
    int pistesVideo = 0;
    for (const Morceau &x : morceaux)
        if (!x.son)
            pistesVideo = std::max(pistesVideo, x.piste + 1);
    // les sons seuls vont après les pistes audio prises par le son des vidéos
    auto pisteDe = [&](const Morceau &x) {
        const int rang = x.son ? pistesVideo + x.piste : x.piste;
        for (;;) {
            const int id = x.son ? m.pisteAudio(rang) : m.pisteVideo(rang);
            if (id)
                return id;
            m.ajouterPiste(!x.son);
        }
    };
    struct Pose {
        int id, piste, debut;
        double fondu;
    };
    std::vector<Pose> poses;
    for (const Morceau &x : morceaux) {
        const int debut = position + images(x.debut);
        const int duree = std::max(1, images(x.fin) - images(x.debut));
        const int entree = images(x.entree);
        const int piste = pisteDe(x);
        const int id = m.poserMorceau(x.chemin, debut, piste, entree, entree + duree - 1);
        if (id) {
            ++r.clips;
            poses.push_back({id, piste, debut, x.fonduAvant});
        }
    }
    // fondus enchaînés : entre ce clip et celui qui finit là où il commence, sur la même piste
    for (const Pose &p : poses) {
        if (p.fondu <= 0)
            continue;
        for (const ClipPose &c : m.clips())
            if (c.piste == p.piste && c.fin() == p.debut && c.id != p.id) {
                if (m.ajouterTransition(c.id, p.id, QStringLiteral("fondu"), std::max(2, images(p.fondu))))
                    ++r.transitions;
                break;
            }
    }
}

// ---------- Final Cut Pro XML ----------------------------------------------------------------------------------

Resultat lireFcp(const QString &fichier, Moteur &m, int position, const QStringList &medias)
{
    Resultat r;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        r.erreur = QObject::tr("Impossible d'ouvrir le fichier.");
        return r;
    }
    const auto racine = lireXml(f);
    const Noeud *xmeml = racine ? racine->enfant(QStringLiteral("xmeml")) : nullptr;
    const Noeud *sequence = xmeml ? xmeml->chercher(QStringLiteral("sequence")) : nullptr;
    const Noeud *media = sequence ? sequence->enfant(QStringLiteral("media")) : nullptr;
    if (!media) {
        r.erreur = QObject::tr("Ce fichier XML n'est pas un montage Final Cut Pro XML (xmeml).");
        return r;
    }
    r.lu = true;
    const double ipsSequence = cadence(sequence->enfant(QStringLiteral("rate")), 25);
    Chercheur chercheur(QFileInfo(fichier).absolutePath(), medias);

    // fichiers : décrits une fois (avec leur id), ensuite seulement cités par leur id
    QHash<QString, QString> chemins;  // id -> chemin trouvé ("" si introuvable)
    QHash<QString, double> cadences;  // id -> cadence du fichier
    std::function<void(const Noeud &)> fichiers = [&](const Noeud &n) {
        for (const auto &e : n.enfants) {
            if (e->nom == QLatin1String("file") && e->enfant(QStringLiteral("pathurl"))) {
                const QString id = e->attributs.value(QStringLiteral("id"));
                const QString trouve = chercheur.trouver(cheminDeUrl(e->valeur(QStringLiteral("pathurl"))),
                                                         e->valeur(QStringLiteral("name")));
                if (trouve.isEmpty())
                    r.manquants << QDir::toNativeSeparators(cheminDeUrl(e->valeur(QStringLiteral("pathurl"))));
                chemins.insert(id, trouve);
                cadences.insert(id, cadence(e->enfant(QStringLiteral("rate")), ipsSequence));
            }
            fichiers(*e);
        }
    };
    fichiers(*xmeml);

    std::vector<Morceau> morceaux;
    for (bool son : {false, true}) {
        const Noeud *genre = media->enfant(son ? QStringLiteral("audio") : QStringLiteral("video"));
        if (!genre)
            continue;
        int rang = 0;
        for (const Noeud *piste : genre->tous(QStringLiteral("track"))) {
            // son stéréo écrit sur deux pistes (gauche, droite) : la deuxième est le même son
            if (son && piste->attributs.value(QStringLiteral("currentExplodedTrackIndex")).toInt() > 0)
                continue;
            if (piste->valeur(QStringLiteral("enabled")).compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0) {
                ++rang;
                continue;
            }
            // les éléments dans l'ordre : un clip à -1 commence (ou finit) au milieu d'une transition
            const Noeud *precedente = nullptr;
            const auto &enfants = piste->enfants;
            for (size_t i = 0; i < enfants.size(); ++i) {
                const Noeud &e = *enfants[i];
                if (e.nom == QLatin1String("transitionitem")) {
                    precedente = &e;
                    continue;
                }
                if (e.nom != QLatin1String("clipitem"))
                    continue;
                if (e.valeur(QStringLiteral("enabled")).compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0) {
                    ++r.ignores;
                    continue;
                }
                const Noeud *fichierClip = e.enfant(QStringLiteral("file"));
                const QString idFichier = fichierClip ? fichierClip->attributs.value(QStringLiteral("id")) : QString();
                if (!fichierClip || !chemins.contains(idFichier)) {
                    ++r.ignores; // titre, générateur, séquence imbriquée…
                    continue;
                }
                const QString chemin = chemins.value(idFichier);
                if (chemin.isEmpty())
                    continue;
                double debut = e.valeur(QStringLiteral("start")).toDouble();
                double fin = e.valeur(QStringLiteral("end")).toDouble();
                double fondu = 0;
                auto milieu = [](const Noeud *t) {
                    return (t->valeur(QStringLiteral("start")).toDouble() + t->valeur(QStringLiteral("end")).toDouble())
                           / 2;
                };
                if (debut < 0 && precedente) {
                    debut = milieu(precedente);
                    fondu = (precedente->valeur(QStringLiteral("end")).toDouble()
                             - precedente->valeur(QStringLiteral("start")).toDouble())
                            / ipsSequence;
                }
                if (fin < 0)
                    for (size_t k = i + 1; k < enfants.size(); ++k)
                        if (enfants[k]->nom == QLatin1String("transitionitem")) {
                            fin = milieu(enfants[k].get());
                            break;
                        } else if (enfants[k]->nom == QLatin1String("clipitem")) {
                            break;
                        }
                const double ipsClip = cadence(e.enfant(QStringLiteral("rate")), cadences.value(idFichier, ipsSequence));
                double entree = e.valeur(QStringLiteral("in")).toDouble();
                if (fin <= debut)
                    continue;
                // après une transition, « in » est souvent l'image du début de la transition, pas celle de la coupe : la
                // longueur du passage (out - in) le dit
                if (fondu > 0) {
                    const double moitie = fondu / 2;
                    const double passage = (e.valeur(QStringLiteral("out")).toDouble() - entree) / ipsClip;
                    double jusque = (fin - debut) / ipsSequence;
                    if (e.valeur(QStringLiteral("end")).toDouble() < 0) // une autre transition à la fin
                        for (size_t k = i + 1; k < enfants.size(); ++k)
                            if (enfants[k]->nom == QLatin1String("transitionitem")) {
                                const double demi = (enfants[k]->valeur(QStringLiteral("end")).toDouble()
                                                     - enfants[k]->valeur(QStringLiteral("start")).toDouble()) / 2 / ipsSequence;
                                if (passage > jusque + (moitie + demi) / 2)
                                    jusque += demi;
                                break;
                            }
                    if (passage > jusque + moitie / 2)
                        entree += moitie * ipsClip;
                }
                Morceau x;
                x.chemin = chemin;
                x.son = son;
                x.piste = rang;
                x.debut = debut / ipsSequence;
                x.fin = fin / ipsSequence;
                x.entree = entree / ipsClip;
                x.fonduAvant = fondu;
                // le son d'une vidéo suit son image : on ne garde que les sons seuls
                if (son && aUneImage(chemin))
                    continue;
                morceaux.push_back(x);
                precedente = nullptr;
            }
            ++rang;
        }
    }
    poser(morceaux, m, position, r);
    return r;
}

// ---------- EDL CMX 3600 ---------------------------------------------------------------------------------------

Resultat lireEdl(const QString &fichier, Moteur &m, int position, const QStringList &medias)
{
    Resultat r;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        r.erreur = QObject::tr("Impossible d'ouvrir le fichier.");
        return r;
    }
    QTextStream flux(&f);
    struct Evenement {
        QString bobine, pistes, transition;
        int duree = 0;
        QString tc[4];
        QString nom;
    };
    std::vector<Evenement> evenements;
    static const QRegularExpression ligneEvenement(
        QStringLiteral(R"(^\s*(\d{1,4})\s+(\S+)\s+(\S+)\s+(C|D|W\d+|K\S*)\s+(\d+\s+)?(\d\d:\d\d:\d\d[:;]\d\d)\s+(\d\d:\d\d:\d\d[:;]\d\d)\s+(\d\d:\d\d:\d\d[:;]\d\d)\s+(\d\d:\d\d:\d\d[:;]\d\d))"));
    static const QRegularExpression nomClip(QStringLiteral(R"(^\*\s*FROM CLIP NAME:\s*(.+)$)"),
                                            QRegularExpression::CaseInsensitiveOption);
    bool titre = false;
    while (!flux.atEnd()) {
        const QString l = flux.readLine();
        if (l.startsWith(QLatin1String("TITLE:"), Qt::CaseInsensitive))
            titre = true;
        if (const auto x = ligneEvenement.match(l); x.hasMatch()) {
            Evenement e;
            e.bobine = x.captured(2);
            e.pistes = x.captured(3).toUpper();
            e.transition = x.captured(4).toUpper();
            e.duree = x.captured(5).trimmed().toInt();
            for (int k = 0; k < 4; ++k)
                e.tc[k] = x.captured(6 + k);
            evenements.push_back(e);
        } else if (const auto n = nomClip.match(l); n.hasMatch() && !evenements.empty()) {
            evenements.back().nom = n.captured(1).trimmed();
        }
    }
    if (evenements.empty()) {
        r.erreur = QObject::tr("Aucun événement de montage trouvé : ce n'est pas une EDL CMX 3600.");
        return r;
    }
    r.lu = titre || !evenements.empty();
    Chercheur chercheur(QFileInfo(fichier).absolutePath(), medias);

    // cadence des codes temporels : celle de la première vidéo trouvée (une EDL ne la donne pas)
    double ips = 0;
    for (const Evenement &e : evenements) {
        const QString c = chercheur.trouver(QString(), e.nom.isEmpty() ? e.bobine : e.nom);
        if (c.isEmpty())
            continue;
        Mlt::Profile profil;
        Mlt::Producer p(profil, c.toUtf8().constData());
        if (p.is_valid() && p.get_double("meta.media.frame_rate_num") > 0) {
            ips = p.get_double("meta.media.frame_rate_num") / std::max(1.0, p.get_double("meta.media.frame_rate_den"));
            break;
        }
    }
    if (ips <= 0)
        ips = m.ips() > 0 ? m.ips() : 25;
    const int base = int(std::lround(ips));
    auto secondes = [&](const QString &tc) {
        const QStringList p = tc.split(QRegularExpression(QStringLiteral("[:;]")));
        if (p.size() != 4)
            return 0.0;
        const double images = ((p[0].toInt() * 60.0 + p[1].toInt()) * 60 + p[2].toInt()) * base + p[3].toInt();
        return images / ips;
    };
    double origine = 1e18; // le montage commence souvent à 01:00:00:00
    for (const Evenement &e : evenements)
        origine = std::min(origine, secondes(e.tc[2]));

    std::vector<Morceau> morceaux;
    for (const Evenement &e : evenements) {
        if (e.bobine.compare(QLatin1String("BL"), Qt::CaseInsensitive) == 0
            || e.bobine.compare(QLatin1String("BLACK"), Qt::CaseInsensitive) == 0) {
            continue; // noir
        }
        const double debut = secondes(e.tc[2]) - origine, fin = secondes(e.tc[3]) - origine;
        if (fin <= debut)
            continue; // ligne « de » d'un fondu (durée nulle)
        const QString nom = e.nom.isEmpty() ? e.bobine : e.nom;
        const QString chemin = chercheur.trouver(QString(), nom);
        if (chemin.isEmpty()) {
            if (!r.manquants.contains(nom))
                r.manquants << nom;
            continue;
        }
        const bool image = e.pistes.contains(QLatin1Char('V')) || e.pistes == QLatin1String("B");
        Morceau x;
        x.chemin = chemin;
        x.son = !image;
        x.piste = 0;
        if (!image) { // A, A2, AA… : piste audio (le son d'une vidéo suit déjà son image)
            static const QRegularExpression chiffre(QStringLiteral("A(\\d)"));
            if (const auto c = chiffre.match(e.pistes); c.hasMatch())
                x.piste = std::max(0, c.captured(1).toInt() - 1);
            if (aUneImage(chemin))
                continue;
        }
        x.debut = debut;
        x.fin = fin;
        x.entree = secondes(e.tc[0]);
        x.fonduAvant = e.transition == QLatin1String("D") ? e.duree / ips : 0;
        morceaux.push_back(x);
    }
    poser(morceaux, m, position, r);
    return r;
}

} // namespace

Resultat importer(const QString &fichier, Moteur &m, int position, const QStringList &medias)
{
    m.commencerLot();
    Resultat r = fichier.endsWith(QLatin1String(".edl"), Qt::CaseInsensitive) ? lireEdl(fichier, m, position, medias)
                                                                               : lireFcp(fichier, m, position, medias);
    m.finirLot(r.clips > 0 ? QObject::tr("Importer un montage") : QString());
    return r;
}

} // namespace importation
