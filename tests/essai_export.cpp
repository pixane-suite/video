// Essai automatique de l'exportation : un petit montage est exporté avec chaque préréglage, puis un montage court
// avec chaque format, codec et calcul (NVIDIA, Intel, processeur) ; chaque fichier produit est relu.
// Usage : essai_export.exe <vidéo de 150 images à 25 i/s> <dossier de sortie>
// Renvoie 0 si tout est juste.

#include "../src/dossiers.h"
#include "../src/etiquettes.h"
#include "../src/projets_motion.h"
#include "../src/exportation.h"
#include "../src/moteur.h"
#include "../src/volume_r128.h"
#include "../src/ondes.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSettings>
#include <QThread>
#include <QTimer>

#include <Mlt.h>

#include <clocale>
#include <cmath>
#include <memory>
#include <random>
#include <functional>
#include <cstdio>

namespace {
int g_erreurs = 0;

void verifier(bool ok, const QString &quoi)
{
    std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
    if (!ok)
        ++g_erreurs;
}

// Lance pixane-export comme la file d'exportation ; renvoie le code de retour.
int exporter(const QString &montage, const QString &sortie, const QStringList &proprietes, QString &journal)
{
    QProcess p;
    p.start(exportation::programme(), QStringList{montage, sortie} + proprietes);
    p.waitForFinished(600000);
    journal = QString::fromUtf8(p.readAllStandardError()).right(600);
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}

// Son d'essai : une note par canal (6 canaux : avant gauche, avant droite, centre, graves, arrière gauche, droite).
const int NOTES[6] = {300, 500, 1000, 50, 1700, 2300};

void ecrireWav(const QString &chemin, int canaux, double secondes)
{
    const int n = int(48000 * secondes);
    QByteArray d;
    auto u16 = [&](int v) { d.append(char(v & 255)).append(char((v >> 8) & 255)); };
    auto u32 = [&](unsigned v) { u16(int(v & 0xffff)); u16(int(v >> 16)); };
    const unsigned octets = unsigned(n * canaux * 2);
    d.append("RIFF");
    u32(octets + 60);
    d.append("WAVEfmt ");
    u32(40);
    u16(0xfffe); // WAVE_FORMAT_EXTENSIBLE
    u16(canaux);
    u32(48000);
    u32(48000u * canaux * 2);
    u16(canaux * 2);
    u16(16);
    u16(22);
    u16(16);
    u32(canaux == 6 ? 0x3f : 3);
    u16(1);
    u16(0);
    d.append("\x00\x00\x10\x00\x80\x00\x00\xaa\x00\x38\x9b\x71", 12);
    d.append("data");
    u32(octets);
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < canaux; ++c)
            u16(int(std::lround(8000 * std::sin(2 * 3.14159265358979 * NOTES[c] * i / 48000.0))));
    QFile f(chemin);
    if (f.open(QIODevice::WriteOnly))
        f.write(d);
}

// Force (0 à 1) de chaque note dans chaque canal, pendant 0,4 s à partir de « secondes » (moyenne de morceaux de
// 40 ms : les temps arrondis du MKV et du MP3 décalent un peu chaque lecture).
QVector<QVector<double>> notes(const QString &fichier, int canaux, double secondes)
{
    Mlt::Profile profil;
    profil.set_frame_rate(25, 1);
    Mlt::Producer p(profil, "avformat-novalidate", fichier.toUtf8().constData());
    QVector<QVector<double>> r(canaux, QVector<double>(6, 0));
    QVector<QVector<float>> x(canaux);
    for (int k = 0; k < 10 && p.is_valid(); ++k) {
        p.seek(int(secondes * 25) + k);
        std::unique_ptr<Mlt::Frame> t(p.get_frame());
        mlt_audio_format f = mlt_audio_f32le;
        int hz = 48000, c = canaux, n = 1920;
        const void *s = t->get_audio(f, hz, c, n);
        if (!s || c != canaux)
            return {};
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < c; ++j) {
                double v = 0;
                if (f == mlt_audio_f32le)
                    v = static_cast<const float *>(s)[i * c + j];
                else if (f == mlt_audio_float)
                    v = static_cast<const float *>(s)[j * n + i];
                else if (f == mlt_audio_s16)
                    v = static_cast<const int16_t *>(s)[i * c + j] / 32768.0;
                else if (f == mlt_audio_s32)
                    v = static_cast<const int32_t *>(s)[j * n + i] / 2147483648.0;
                else if (f == mlt_audio_s32le)
                    v = static_cast<const int32_t *>(s)[i * c + j] / 2147483648.0;
                else
                    return {};
                x[j] << float(v);
            }
    }
    for (int j = 0; j < canaux; ++j)
        for (int m = 0; m < 6; ++m) {
            for (int d = 0; d + 1920 <= x[j].size(); d += 1920) {
                double re = 0, im = 0;
                for (int i = 0; i < 1920; ++i) {
                    re += x[j][d + i] * std::cos(2 * 3.14159265358979 * NOTES[m] * i / 48000.0);
                    im += x[j][d + i] * std::sin(2 * 3.14159265358979 * NOTES[m] * i / 48000.0);
                }
                r[j][m] += 2 * std::hypot(re, im) / 1920 / 10;
            }
        }
    return r;
}

QString montrer(const QVector<QVector<double>> &v)
{
    QStringList l;
    for (const auto &c : v) {
        QStringList n;
        for (int m = 0; m < 6; ++m)
            if (c[m] > 0.02)
                n << QStringLiteral("%1:%2").arg(NOTES[m]).arg(c[m], 0, 'f', 3);
        l << (n.isEmpty() ? QStringLiteral("-") : n.join(QLatin1Char(' ')));
    }
    return l.join(QStringLiteral(" | "));
}

// Chaque canal contient sa note, et elle seule, avec la force voulue ?
bool bons(const QVector<QVector<double>> &v, const QVector<double> &voulu, double marge = 0.03)
{
    if (v.size() < voulu.size())
        return false;
    for (int j = 0; j < voulu.size(); ++j)
        for (int m = 0; m < 6; ++m)
            if (std::abs(v[j][m] - (m == j ? voulu[j] : 0)) > marge)
                return false;
    return true;
}

void sansSon(Moteur &m)
{
    for (const ClipPose &c : m.clips())
        if (c.estSon) {
            m.delier(c.id);
            m.supprimer(c.id, false);
        }
}

// Codecs du son, 5.1 et son recopié, avec de vrais montages (image, volume, mélange).
void essaiSons(const QString &video, const QDir &dossier)
{
    const QString s51 = dossier.filePath("notes51.wav"), s2 = dossier.filePath("notes2.wav");
    ecrireWav(s51, 6, 6);
    ecrireWav(s2, 2, 6);
    const etiquettes::Infos ETIQ{QStringLiteral("Élodie & l'été"), QStringLiteral("Été à Liège : 100% = oui"), QStringLiteral("1995")};
    int etiquettesJustes = 0;
    bool sonieEssai = false; // les autres essais vérifient des niveaux exacts : pas de volume final
    auto lancer = [&](Moteur &m, const QString &nom, exportation::Reglages r, const QStringList &plus, QString &sortie) {
        r = exportation::Reglages::depuis(r.json());
        if (!sonieEssai)
            r.sonie = 0;
        r.cote = r.video.isEmpty() ? 0 : 480;
        const QSize taille = exportation::tailleExport(m.tailleImage(), m.rapportAffichage(), r);
        const QString montage = dossier.filePath(nom + ".mlt");
        sortie = dossier.filePath(nom + "." + exportation::extension(r));
        QFile::remove(sortie);
        QString journal;
        m.enregistrerMontage(montage);
        exportation::adapterTaille(montage, taille);
        const int code = exporter(montage, sortie, exportation::proprietes(r, taille, m.ips()) + etiquettes::proprietes(ETIQ) + plus, journal);
        QFile::remove(montage);
        if (code)
            std::printf("        %s\n", qPrintable(journal.trimmed()));
        else if (const etiquettes::Infos i = etiquettes::lire(sortie); etiquettes::formatPossible(r.format) && i.json() != ETIQ.json())
            verifier(false, QStringLiteral("%1 : étiquettes « %2 | %3 | %4 »").arg(nom, i.artiste, i.titre, i.annee));
        else if (etiquettes::formatPossible(r.format))
            ++etiquettesJustes;
        verifier(!journal.contains(ETIQ.artiste), "étiquettes absentes du journal");
        return code;
    };
    const double V = 8000 / 32768.0;
    {
        Moteur m;
        m.poser(video, 0, m.pisteVideo(0));
        sansSon(m);
        m.poser(s51, 0, m.pisteAudio(0));
        for (const auto &f : exportation::formats())
            for (const QString &s : f.sons) {
                for (int canaux : {2, 6}) {
                    if (canaux == 6 && !exportation::accepte51(s))
                        continue;
                    exportation::Reglages r;
                    r.format = f.cle;
                    r.video = f.videos.value(0);
                    r.son = s;
                    r.canaux = canaux;
                    r.debitSon = 448;
                    QString sortie;
                    const int code = lancer(m, QStringLiteral("son-%1-%2-%3").arg(f.cle, s).arg(canaux), r, {}, sortie);
                    const auto n = notes(sortie, canaux, 2);
                    // stéréo : centre et arrières mélangés à l'avant (graves oubliés)
                    const bool ok = canaux == 6 ? bons(n, QVector<double>(6, V))
                                                : n.size() == 2 && std::abs(n[0][0] - V) < 0.05
                                                      && std::abs(n[1][1] - V) < 0.05 && n[0][1] < 0.03 && n[0][2] > 0.1
                                                      && n[1][2] > 0.1 && n[0][4] > 0.1 && n[1][5] > 0.1;
                    verifier(code == 0 && ok, QStringLiteral("son %1 / %2, %3 canaux : code %4, %5")
                                                  .arg(f.cle, s).arg(canaux).arg(code).arg(montrer(n)));
                }
            }
        // débits proposés : tous acceptés par l'encodeur
        for (const QString &s : QStringList{"aac", "mp3", "opus", "ac3", "eac3", "dts"})
            for (int canaux : {1, 2, 6}) {
                if (qEnvironmentVariableIsSet("PIXANE_ESSAI_RAPIDE") || (canaux == 6 && !exportation::accepte51(s)))
                    continue;
                for (int d : exportation::debitsSon(s, canaux)) {
                    exportation::Reglages r;
                    r.format = "mkv";
                    r.son = s;
                    r.canaux = canaux;
                    r.debitSon = d;
                    QString sortie;
                    const int code = lancer(m, "debit", r, {}, sortie);
                    verifier(code == 0 && !m.analyser(sortie).codecAudio.isEmpty(),
                             QStringLiteral("débit %1 %2 kb/s, %3 canaux").arg(s).arg(d).arg(canaux));
                }
            }
        // encodeur qui refuse ses réglages : erreur, pas un fichier muet
        exportation::Reglages r;
        r.format = "mkv";
        QString sortie;
        const int code = lancer(m, "refus", r, {"acodec=dca", "astrict=experimental", "ab=192k"}, sortie);
        verifier(code == 3, QStringLiteral("son impossible à encoder : code %1 (3 attendu)").arg(code));
    }
    {
        // vrai montage : 5.1 à -6 dB, puis avec de la stéréo sur une autre piste
        Moteur m;
        m.poser(video, 0, m.pisteVideo(0));
        sansSon(m);
        const int x = m.poser(s51, 0, m.pisteAudio(0));
        m.reglerVolume(x, -6.0206, {});
        int a2 = m.pisteAudio(1);
        if (!a2)
            a2 = m.ajouterPiste(false);
        exportation::Reglages r;
        r.format = "mkv";
        r.son = "ac3";
        r.canaux = 6;
        r.debitSon = 640;
        QString sortie;
        int code = lancer(m, "volume51", r, {}, sortie);
        auto n = notes(sortie, 6, 2);
        verifier(code == 0 && bons(n, QVector<double>(6, V / 2)), "5.1 à -6 dB : " + montrer(n));
        m.poser(s2, 0, a2);
        code = lancer(m, "melange51", r, {}, sortie);
        n = notes(sortie, 6, 2);
        verifier(code == 0 && n.size() == 6 && std::abs(n[0][0] - 1.5 * V) < 0.04 && std::abs(n[1][1] - 1.5 * V) < 0.04
                     && std::abs(n[2][2] - V / 2) < 0.03 && std::abs(n[4][4] - V / 2) < 0.03
                     && std::abs(n[5][5] - V / 2) < 0.03,
                 "5.1 à -6 dB + stéréo : " + montrer(n));
    }
    {
        // fondu croisé au milieu, fondu de fermeture, ralenti : les six canaux suivent
        Moteur m;
        const int a1 = m.pisteAudio(0);
        const int x = m.poser(s51, 0, a1);
        m.rogner(x, false, 100);
        const int y = m.poser(s51, 100, a1);
        m.rogner(y, false, 200);
        const int t = m.ajouterTransition(x, y, QStringLiteral("fondu"), 20);
        Fondu f;
        f.duree = 50;
        m.reglerFondu(y, false, f);
        exportation::Reglages r;
        r.format = "wav";
        r.video.clear();
        r.son = "pcm24";
        r.canaux = 6;
        QString sortie;
        int code = lancer(m, "fondus51", r, {}, sortie);
        auto n = notes(sortie, 6, 1);
        verifier(t && code == 0 && bons(n, QVector<double>(6, V)), "5.1, avant le fondu croisé : " + montrer(n));
        n = notes(sortie, 6, 150 / m.ips() + 25 / m.ips() - 0.2);
        bool egaux = n.size() == 6;
        for (int j = 0; j < 6 && egaux; ++j)
            egaux = std::abs(n[j][j] - n[0][0]) < 0.02 && n[j][j] > 0.05 && n[j][j] < 0.2;
        verifier(egaux, "5.1, milieu du fondu de fermeture : " + montrer(n));
        m.reglerVitesse(x, 0.5, false);
        code = lancer(m, "ralenti51", r, {}, sortie);
        n = notes(sortie, 6, 1);
        std::printf("        ralenti 5.1 : code %d, %s\n", code, qPrintable(montrer(n)));
        verifier(code == 0 && n.size() == 6, "5.1 ralenti : exporté");
    }
    // son recopié
    QString source;
    {
        Moteur m;
        m.poser(video, 0, m.pisteVideo(0));
        sansSon(m);
        m.poser(s51, 0, m.pisteAudio(0));
        exportation::Reglages r;
        r.format = "mkv";
        r.son = "eac3";
        r.canaux = 6;
        r.debitSon = 640;
        verifier(lancer(m, "source-eac3", r, {}, source) == 0, "fichier d'origine E-AC3 5.1");
    }
    Moteur m;
    const int id = m.poser(source, 25, m.pisteVideo(0));
    auto c = m.sonCopiable();
    verifier(c.possible && c.codec == "eac3" && std::abs(c.debut - 25 / m.ips()) < 0.01 && c.entree == 0,
             QStringLiteral("son recopiable : %1 %2").arg(c.possible).arg(c.codec));
    for (const QString &f : QStringList{"mkv", "mp4", "mov"}) {
        verifier(exportation::copiePossible(f, c.codec), "copie possible en " + f);
        exportation::Reglages r;
        r.format = f;
        r.video = "h264";
        r.son = "copie";
        QString sortie;
        const int code = lancer(m, "copie-" + f, r, exportation::proprietesCopie(c.fichier, c.entree, c.duree, c.debut), sortie);
        const auto i = m.analyser(sortie);
        const auto n = notes(sortie, 6, 3);
        verifier(code == 0 && i.codecAudio == c.codec && bons(n, QVector<double>(6, V)),
                 QStringLiteral("copie %1 : code %2, %3 ; %4").arg(f).arg(code).arg(i.codecAudio, montrer(n)));
        verifier(!QFile::exists(sortie + ".image.part"), "fichier temporaire effacé");
    }
    verifier(!exportation::copiePossible("webm", c.codec), "pas de copie E-AC3 en WebM");
    // coupé au milieu (rien d'enlevé) : encore recopiable ; modifié : non
    m.couperA(25 + 50, id);
    verifier(m.clips().size() > 2 && m.sonCopiable().possible, "clip coupé sans rien enlever : recopiable");
    m.annuler();
    {   // morceau désactivé : le son ne doit pas être recopié tel quel (on l'entendrait sur l'image noire)
        m.couperA(25 + 50, id);
        m.couperA(25 + 100);
        int milieu = 0, dernier = 0;
        for (const ClipPose &k : m.clips())
            if (!k.estSon && k.debut == 25 + 50)
                milieu = k.id;
            else if (!k.estSon && k.debut == 25 + 100)
                dernier = k.id;
        verifier(m.clips().size() == 6 && milieu && dernier, "coupé en trois morceaux");
        m.reglerActif(milieu, false);
        verifier(!m.sonCopiable().possible, "morceau du milieu désactivé : pas recopiable");
        m.annuler();
        m.reglerActif(dernier, false);
        c = m.sonCopiable();
        verifier(c.possible && std::abs(c.duree - 100 / m.ips()) < 0.01,
                 QStringLiteral("dernier morceau désactivé : recopié jusqu'à lui (%1 s)").arg(c.duree));
        m.annuler();
        m.annuler();
        m.annuler();
        verifier(m.clips().size() == 2 && m.sonCopiable().possible, "morceaux désactivés : tout est remis");
    }
    for (const ClipPose &k : m.clips())
        if (k.estSon)
            m.reglerVolume(k.id, -3, {});
    verifier(!m.sonCopiable().possible, "volume changé : pas recopiable");
    m.annuler();
    verifier(m.sonCopiable().possible, "volume remis : recopiable");
    Effets e;
    e.zoom = 110;
    m.reglerEffets(id, e);
    verifier(m.sonCopiable().possible, "effet sur l'image seule : recopiable");
    m.rogner(id, true, 25 + 30);
    c = m.sonCopiable();
    verifier(c.possible && std::abs(c.entree - 30 / m.ips()) < 0.01,
             QStringLiteral("rogné au début : entrée %1 s").arg(c.entree));
    {   // volume final : un son fort et le même 20 dB plus faible sortent au même volume perçu
        sonieEssai = true;
        for (int cible : {-14, -23}) {
            double mesures[2] = {0, 0};
            for (int k = 0; k < 2; ++k) {
                Moteur t;
                t.poser(video, 0, t.pisteVideo(0));
                sansSon(t);
                const int x = t.poser(s2, 0, t.pisteAudio(0));
                t.reglerVolume(x, k ? -20 : 0, {});
                exportation::Reglages r;
                r.format = "mkv";
                r.son = "flac";
                r.sonie = cible;
                QString sortie;
                const int code = lancer(t, QStringLiteral("sonie%1_%2").arg(-cible).arg(k), r, {}, sortie);
                std::atomic_bool arret = false;
                const sonie::Mesure m = sonie::mesurer(sortie, 0, 100000, 25, 1, arret);
                mesures[k] = m.ok ? m.lufs : 0;
                verifier(code == 0 && m.ok && std::abs(m.lufs - cible) < 0.7 && m.crete < -0.9,
                         QStringLiteral("volume final %1 LUFS (son %2) : %3 LUFS mesurés, crête %4 dB")
                             .arg(cible).arg(k ? "à -20 dB" : "normal").arg(m.lufs, 0, 'f', 1).arg(m.crete, 0, 'f', 1));
            }
            verifier(std::abs(mesures[0] - mesures[1]) < 0.5, QStringLiteral("volume final %1 : les deux exports pareils").arg(cible));
        }
        exportation::Reglages r;
        r.format = "mkv";
        r.son = "flac";
        r.sonie = -14;
        verifier(exportation::proprietes(r, QSize(640, 360), 25).contains("sonie=-14"), "volume final passé à pixane-export");
        r.sonie = 0;
        verifier(!exportation::proprietes(r, QSize(640, 360), 25).join(' ').contains("sonie"), "tel quel : pas de réglage");
        sonieEssai = false;
    }
    {
        Moteur t;
        t.poser(video, 0, t.pisteVideo(0));
        sansSon(t);
        exportation::Reglages r;
        QString sortie;
        verifier(lancer(t, "muet", r, {}, sortie) == 0, "montage sans son : exporté");
        verifier(!t.sonCopiable().possible, "montage sans son : rien à recopier");
    }
    verifier(etiquettesJustes > 10, QStringLiteral("artiste, titre et année relus dans %1 fichiers").arg(etiquettesJustes));
}
// Pistes de son d'un fichier et canaux d'un son 5.1 : volume, coupés, écoutés seuls, séparés, en stéréo et en 5.1.
void essaiPistes(const QString &video, const QDir &dossier)
{
    const QString s51 = dossier.filePath("p-notes51.wav");
    ecrireWav(s51, 6, 6);
    auto rendre = [&](Moteur &m, int canaux, const QString &nom) {
        const QString montage = dossier.filePath("p-" + nom + ".mlt"), sortie = dossier.filePath("p-" + nom + QString::number(canaux) + ".wav");
        QFile::remove(sortie);
        QString journal;
        m.enregistrerMontage(montage);
        exporter(montage, sortie, {"f=wav", "acodec=pcm_s16le", "ar=48000", QStringLiteral("ac=%1").arg(canaux), "vn=1"}, journal);
        return notes(sortie, canaux, 1.0);
    };
    auto pareil = [](const QVector<QVector<double>> &a, const QVector<QVector<double>> &b, const QVector<double> &g, double marge = 0.01) {
        if (a.isEmpty() || a.size() != b.size())
            return false;
        for (int j = 0; j < a.size(); ++j)
            for (int k = 0; k < 6; ++k)
                if (std::abs(a[j][k] - b[j][k] * g[k]) > marge)
                    return false;
        return true;
    };
    const QVector<double> UN(6, 1.0);
    Moteur m;
    const int id = m.poser(s51, 0, m.pisteAudio(0));
    verifier(id && m.clip(id).nombreCanaux() == 6, "clip 5.1 : 6 canaux reconnus");
    const auto b2 = rendre(m, 2, "base"), b6 = rendre(m, 6, "base");
    verifier(bons(b6, {0.244, 0.244, 0.244, 0.244, 0.244, 0.244}), "sans réglage, en 5.1 : " + montrer(b6));
    std::printf("        sans réglage, en stéréo : %s\n", qPrintable(montrer(b2)));

    ReglageCanaux r;
    r.db = {0, 0, -6.0206};
    r.muets = 1u << 4;
    verifier(m.reglerMix(id, r), "régler les canaux");
    const QVector<double> g{1, 1, 0.5, 1, 0, 1};
    auto v6 = rendre(m, 6, "mix"), v2 = rendre(m, 2, "mix");
    verifier(pareil(v6, b6, g), "centre à -6 dB, arrière gauche coupé, en 5.1 : " + montrer(v6));
    verifier(pareil(v2, b2, g), "pareil en stéréo, le reste ne change pas : " + montrer(v2));
    m.couperA(60);
    verifier(m.clips().size() == 2 && m.clips().last().mix == r, "couper : les deux morceaux gardent leurs canaux");
    QVector<int> deuxMorceaux;
    for (const ClipPose &c : m.clips())
        deuxMorceaux << c.id;
    verifier(m.fusionner(deuxMorceaux).size() == 1, "fusionner les deux morceaux");
    v6 = rendre(m, 6, "fusion");
    verifier(pareil(v6, b6, g), "élément fusionné : canaux réglés pareil : " + montrer(v6));
    m.annuler();
    m.annuler();
    {
        Moteur n;
        n.depuisJson(m.versJson(QString()), QString());
        verifier(n.clips().size() == 1 && n.clips().first().mix == r, "projet enregistré et rouvert : canaux gardés");
    }
    m.reglerVitesse(id, 0.5, false);
    v6 = rendre(m, 6, "lent");
    // à demi-vitesse, chaque note est plus grave ou décalée : on compare au même clip sans réglage
    m.reglerMix(id, {});
    const auto l6 = rendre(m, 6, "lent-base");
    bool lent = v6.size() == 6 && l6.size() == 6 && l6[2][1] > 0.1;
    for (int j = 0; lent && j < 6; ++j)
        for (int k = 0; k < 6; ++k)
            lent &= std::abs(v6[j][k] - l6[j][k] * g[j]) < 0.02;
    verifier(lent, "clip ralenti : canaux réglés pareil : " + montrer(v6));
    m.annuler();
    m.annuler();
    r = {};
    r.seuls = 1u << 2;
    m.reglerMix(id, r);
    v2 = rendre(m, 2, "seul");
    verifier(pareil(v2, b2, {0, 0, 1, 0, 0, 0}), "centre écouté seul : " + montrer(v2));
    m.reglerMix(id, {});
    verifier(m.clip(id).mix.neutre(), "canaux remis comme à l'origine");

    r = {};
    r.db = {0, -6.0206};
    r.muets = 1u << 3;
    m.reglerMix(id, r);
    const QVector<int> ids = m.separerCanaux(id);
    verifier(ids.size() == 6 && m.clips().size() == 6, "séparer en six clips");
    QSet<int> pistes;
    for (const ClipPose &c : m.clips())
        pistes.insert(c.piste);
    verifier(pistes.size() == 6, "chacun sur sa piste");
    const QVector<double> h{1, 0.5, 1, 0, 1, 1};
    v6 = rendre(m, 6, "six");
    v2 = rendre(m, 2, "six");
    verifier(pareil(v6, b6, h, 0.015), "six clips ensemble, en 5.1 : même son qu'avant : " + montrer(v6));
    verifier(pareil(v2, b2, h, 0.015), "six clips ensemble, en stéréo : " + montrer(v2));
    if (ids.size() == 6) {
        const PisteInfo p = m.piste(m.clip(ids[2]).piste);
        m.reglerPiste(p.id, p.masquee, true);
        v6 = rendre(m, 6, "sans-centre");
        verifier(pareil(v6, b6, {1, 0.5, 0, 0, 1, 1}, 0.015), "piste du centre coupée : " + montrer(v6));
        m.annuler();
    }
    m.annuler();
    verifier(m.clips().size() == 1 && m.clip(id).mix == r, "annuler la séparation");

    // formes d'onde : une par canal, à peu près aussi vite que celle du son entier
    {
        const QString f = qEnvironmentVariable("PIXANE_ESSAI_ONDES", s51); // un autre fichier, pour la vitesse
        auto attendre = [&](auto lire) {
            QElapsedTimer t;
            t.start();
            while (lire().isEmpty() && t.elapsed() < 60000)
                QThread::msleep(5);
            return t.elapsed();
        };
        const qint64 t1 = attendre([&] { return Ondes::instance().pics(f); });
        const qint64 t2 = attendre([&] { return Ondes::instance().picsCanaux(f); });
        const auto l = Ondes::instance().picsCanaux(f);
        verifier(l.size() == 6 && !l[5].isEmpty() && quint8(l[5][100]) > 100,
                 QStringLiteral("formes d'onde des six canaux : %1 points, %2 ms (son entier : %3 ms)").arg(l.isEmpty() ? 0 : l[0].size()).arg(t2).arg(t1));
        Ondes::instance().arreter();
    }

    // fichier à deux pistes : 5.1 puis stéréo
    Moteur q;
    const int im = q.ajouterALaFin(video);
    sansSon(q);
    q.poser(s51, 0, q.pisteAudio(0)); // le centre (1000 Hz) est des deux côtés de la stéréo : le 5.1 le remet au centre
    Q_UNUSED(im);
    const QString montage = dossier.filePath("p-deux.mlt"), fini = dossier.filePath("p-stereo.mkv"), deux = dossier.filePath("p-deux.mkv");
    QFile::remove(fini);
    QFile::remove(deux);
    QString journal;
    q.enregistrerMontage(montage);
    exporter(montage, fini, {"f=matroska", "vcodec=libopenh264", "acodec=flac", "ar=48000", "ac=2"}, journal);
    exporter(fini, deux, {"ajouter_51=simple", "surround_arriere=60", "f=matroska", "acodec=ac3", "ab=640"}, journal);
    Moteur d;
    const InfosMedia infos = d.analyser(deux, QSize(160, 90));
    verifier(infos.sons.size() == 2 && infos.sons[0].canaux == 6 && infos.sons[1].canaux == 2 && pistesson::resume(infos.sons).startsWith("5.1 + "),
             "fichier à deux pistes : " + pistesson::resume(infos.sons) + " ; " + (infos.sons.isEmpty() ? QString() : pistesson::nom(infos.sons[0])));
    d.ajouterALaFin(deux);
    int son = 0;
    for (const ClipPose &c : d.clips())
        if (c.estSon)
            son = c.id;
    verifier(d.clip(son).nombreCanaux() == 6 && d.controlePistes().autresSons.size() == 1,
             "avertissement : " + d.controlePistes().autresSons.join(", "));
    const auto p0 = rendre(d, 6, "piste0");
    verifier(d.reglerPisteSon(son, 1) && d.clip(son).pisteSon == 1 && d.clip(son).nombreCanaux() == 2, "choisir la piste stéréo");
    const auto p1 = rendre(d, 6, "piste1"), p12 = rendre(d, 2, "piste1");
    std::printf("        piste 5.1 : %s\n", qPrintable(montrer(p0)));
    verifier(p0.size() == 6 && p0[2][2] > 0.1 && p1.size() == 6 && p1[2][2] < 0.01 && p1[0][2] > 0.1, "la piste stéréo est vraiment celle jouée : " + montrer(p1));
    verifier(pareil(p12, b2, UN), "stéréo juste : " + montrer(p12));
    d.reglerVitesse(son, 2, false);
    const auto p2 = rendre(d, 6, "piste1-vite");
    verifier(p2.size() == 6 && p2[1][2] > 0.1 && p2[2][1] + p2[2][2] < 0.01, "accéléré : toujours la piste stéréo : " + montrer(p2));
    {
        Moteur n;
        n.depuisJson(d.versJson(QString()), QString());
        bool ok = false;
        for (const ClipPose &c : n.clips())
            ok |= c.estSon && c.pisteSon == 1;
        verifier(ok, "projet rouvert : piste de son gardée");
    }
    verifier(!d.reglerPisteSon(son, 7), "piste qui n'existe pas : refusée");

    // au hasard : canaux, pistes, séparation, coupes, annuler et refaire ; le projet relu doit rester le même
    {
        std::mt19937 al(27);
        auto n = [&](int k) { return int(al() % unsigned(std::max(1, k))); };
        Moteur h;
        h.ajouterALaFin(deux);
        h.poser(s51, 200, h.pisteAudio(0));
        int faits = 0, faux = 0;
        for (int k = 0; k < 250; ++k) {
            const auto l = h.clips();
            if (l.isEmpty()) {
                h.annuler();
                continue;
            }
            const ClipPose c = l[n(int(l.size()))];
            switch (n(10)) {
            case 0: case 1: {
                ReglageCanaux x;
                for (int j = n(7); j > 0; --j)
                    x.db << n(80) - 65;
                x.muets = unsigned(n(64));
                x.seuls = n(3) ? 0 : unsigned(n(64));
                faits += h.reglerMix(c.id, x);
                break;
            }
            case 2: faits += h.reglerPisteSon(c.id, n(3)); break;
            case 3: if (l.size() < 40) faits += !h.separerCanaux(c.id).isEmpty(); break;
            case 4: faits += h.couperA(c.debut + n(c.duree()), n(2) ? c.id : 0); break;
            case 5: if (n(3) == 0) faits += h.supprimer(c.id, n(2)); break;
            case 6: faits += h.reglerVitesse(c.id, n(2) ? 1 : 0.5 + n(4) * 0.5, n(4) == 0); break;
            case 7: faits += h.delier(c.id); break;
            case 8: {
                const auto avant = h.versJson(QString());
                int a = 0;
                for (int j = 1 + n(4); j > 0 && h.annuler(); --j)
                    ++a;
                while (a-- > 0)
                    h.retablir();
                faux += h.versJson(QString()) != avant;
                break;
            }
            default: h.annuler();
            }
            for (const ClipPose &x : h.clips())
                faux += x.estSon && !x.chemin.isEmpty() && pistesson::canaux(x.chemin, x.pisteSon) <= 0;
        }
        Moteur relu;
        relu.depuisJson(h.versJson(QString()), QString());
        const QJsonObject x = h.versJson(QString()), y = relu.versJson(QString());
        verifier(faits > 60 && !faux && x["clips"] == y["clips"] && x["pistes"] == y["pistes"],
                 QStringLiteral("250 gestes au hasard : %1 faits, %2 faux, projet relu identique").arg(faits).arg(faux));
    }
}

} // namespace

// Dossier de travail vidé entre la mise en file et le calcul (chrypox, 27/12/2026 : bandeaux absents des vidéos) :
// PIXANE_ESSAI_MANQUANTS=<titre .pixmot> ; à lancer avec LOCALAPPDATA à part.
void essaiManquants(const QString &videoOriginale, const QDir &dossier, const QString &pixmot)
{
    const QString video = dossier.filePath(QStringLiteral("source.mp4"));
    QFile::remove(video);
    QFile::copy(videoOriginale, video);
    const QString travail = dossiers::travail(), exports = dossiers::travail(QStringLiteral("exports"));
    auto attendre = [](const std::function<bool()> &fait, int ms) {
        QElapsedTimer c;
        c.start();
        while (!fait() && c.elapsed() < ms)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        return fait();
    };
    exportation::Reglages r;
    r.format = QStringLiteral("mp4");
    r.video = QStringLiteral("h264");
    r.cote = 360;
    QStringList pr;
    QString modele = exports + QStringLiteral("/modele.mlt");
    {
        Moteur m;
        verifier(m.ajouterALaFin(video) > 0, "montage : la vidéo");
        const QString mov = projets_motion::calculer(pixmot, nullptr);
        verifier(!mov.isEmpty() && m.poser(mov, 0, m.pisteVideo(1)) > 0, "montage : titre de Pixane Motion");
        Titre t = titres::parDefaut(QStringLiteral("legende"));
        t.texte = QStringLiteral("Essai du titre");
        verifier(m.ajouterTitre(t, 10) > 0, "montage : titre");
        const QSize taille = exportation::tailleExport(m.tailleImage(), m.rapportAffichage(), r);
        pr = exportation::proprietes(r, taille, m.ips());
        verifier(m.enregistrerMontage(modele) && exportation::adapterTaille(modele, taille), "montage enregistré");
        QFile p(FileExport::projetDe(modele));
        verifier(p.open(QIODevice::WriteOnly) && p.write(QJsonDocument(QJsonObject{{"montage", m.versJson(QString())}}).toJson()) > 0, "copie du projet");
        m.vider();
    }
    int numero = 0;
    auto poser = [&](FileExport &q, const QString &nom) {
        const QString mk = exports + QStringLiteral("/essai-%1.mlt").arg(++numero);
        QFile::copy(modele, mk);
        QFile::copy(FileExport::projetDe(modele), FileExport::projetDe(mk));
        QFile::remove(dossier.filePath(nom));
        return q.ajouter(dossier.filePath(nom), mk, pr, QStringLiteral("Essai"), r.json());
    };
    using E = FileExport::Etat;
    const QString liste = dossier.filePath(QStringLiteral("manquants.pixfile"));
    QString err;
    int cites = 0;
    {
        FileExport f;
        const int a = poser(f, QStringLiteral("reference.mp4"));
        cites = int(exportation::fichiersCites(f.tache(a)->montage).size());
        f.demarrer();
        verifier(attendre([&] { return f.tache(a)->etat == E::Fini; }, 120000), QStringLiteral("référence exportée (%1 fichiers cités)").arg(cites));
        poser(f, QStringLiteral("apres-vidage.mp4"));
        verifier(f.enregistrerFile(liste, &err), "file enregistrée " + err);
        f.toutArreter();
    }
    // sa copie du modèle est mise de côté, puis tout le dossier de travail est effacé, logiciel fermé
    const QString cote = dossier.filePath(QStringLiteral("modele.mlt"));
    for (const QString &x : {cote, FileExport::projetDe(cote)})
        QFile::remove(x);
    QFile::copy(modele, cote);
    QFile::copy(FileExport::projetDe(modele), FileExport::projetDe(cote));
    modele = cote;
    verifier(dossiers::vider(travail) && QDir(travail).isEmpty(), "dossier de travail vidé");
    {
        FileExport f;
        dossiers::travail(QStringLiteral("exports"));
        verifier(f.ouvrirFile(liste, &err) == 1, "file rouverte " + err);
        f.demarrer();
        const auto &t = f.taches().first();
        verifier(attendre([&] { return t.etat == E::Fini || t.etat == E::Erreur; }, 180000) && t.etat == E::Fini,
                 "titres effacés : refaits, puis exportés " + t.erreur);
        verifier(exportation::fichiersCites(t.montage).size() == cites, "autant de fichiers cités qu'avant");
    }
    {   // file en attente, logiciel ouvert : « Vider » laisse ce dont elle a besoin
        FileExport f;
        f.activerListe(exports);
        const int a = poser(f, QStringLiteral("garde.mp4"));
        const int nb = poser(f, QStringLiteral("annule-pendant.mp4"));
        QString perdu;
        exportation::preparerMontage(f.tache(a)->montage, &perdu); // les titres sont là
        f.pauser(a, true);
        f.pauser(a, false);
        QFile inutile(dossiers::travail(QStringLiteral("titres")) + QStringLiteral("/inutile.qoi"));
        inutile.open(QIODevice::WriteOnly);
        inutile.close();
        dossiers::vider(travail, FileExport::fichiersUtiles(exports));
        const QStringList l = exportation::fichiersCites(f.tache(a)->montage);
        verifier(l.size() == cites && std::all_of(l.begin(), l.end(), [](const QString &x) { return QFileInfo::exists(x); })
                     && !inutile.exists() && QFileInfo::exists(f.tache(nb)->montage),
                 "Vider : les fichiers de la file sont gardés, les autres effacés");
        // annulée pendant que ses titres sont refaits : pas d'exportation, la suivante part
        f.toutArreter();
    }
    {   // annuler, retirer et modifier pendant la préparation : rien ne se mélange
        dossiers::vider(travail);
        dossiers::travail(QStringLiteral("exports"));
        FileExport f;
        const int a = poser(f, QStringLiteral("prep-a.mp4")), b = poser(f, QStringLiteral("prep-b.mp4"));
        QTimer::singleShot(50, &f, [&] { f.demarrer(); f.annuler(a); f.retirer(a); f.modifier(b, dossier.filePath(QStringLiteral("prep-b.mp4")), pr, QStringLiteral("B"), r.json()); });
        f.demarrer();
        verifier(attendre([&] { return f.tache(b) && f.tache(b)->etat == E::Fini; }, 180000) && (!f.tache(a) || f.tache(a)->etat == E::Annule)
                     && !QFileInfo::exists(dossier.filePath(QStringLiteral("prep-a.mp4"))),
                 "annulée pendant la préparation : pas exportée, la suivante l'est");
    }
    {   // source disparue : message clair, aucun fichier incomplet, la suivante continue
        QFile::rename(video, video + QStringLiteral(".parti"));
        FileExport f;
        const int a = poser(f, QStringLiteral("incomplet.mp4"));
        f.demarrer();
        verifier(attendre([&] { return f.tache(a)->etat == E::Erreur; }, 60000) && !QFileInfo::exists(dossier.filePath(QStringLiteral("incomplet.mp4")))
                     && f.tache(a)->erreur.contains(QStringLiteral("source.mp4")) && !f.occupe(),
                 "vidéo disparue : exportation refusée, expliquée");
        std::printf("%s\n", qPrintable(f.tache(a)->erreur));
        QFile::rename(video + QStringLiteral(".parti"), video);
        f.refaire(a);
        verifier(attendre([&] { return f.tache(a)->etat == E::Fini; }, 120000), "vidéo revenue : Refaire suffit");
    }
}

int main(int argc, char *argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QGuiApplication app(argc, argv); // les titres sont dessinés avec des polices
    // réglages à part (préréglages à soi), jamais ceux de la vraie installation ; effacés à la fin
    QCoreApplication::setOrganizationName(QStringLiteral("Pixane"));
    QCoreApplication::setApplicationName(qEnvironmentVariable("PIXANE_REGLAGES", QStringLiteral("Pixane Video essai export"))); // deux parties en même temps
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 3) {
        std::printf("usage : essai_export <video> <dossier de sortie>\n");
        return 2;
    }
    verifier(Moteur::demarrer(), "démarrer MLT");
    const QString video = QString::fromLocal8Bit(argv[1]);
    const QDir dossier(QString::fromLocal8Bit(argv[2]));
    QDir().mkpath(dossier.absolutePath());
    const bool nvidia = exportation::nvencDisponible();
    std::printf("        carte NVIDIA (NVENC) : %s\n", nvidia ? "oui" : "non");
    if (const QString pm = qEnvironmentVariable("PIXANE_ESSAI_MANQUANTS"); !pm.isEmpty()) {
        essaiManquants(video, dossier, pm);
        QSettings().clear();
        Moteur::arreter();
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        return g_erreurs ? 1 : 0;
    }
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_PISTES")) { // pistes de son d'un fichier, canaux d'un 5.1
        essaiPistes(video, dossier);
        QSettings().clear();
        Moteur::arreter();
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        return g_erreurs ? 1 : 0;
    }
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_SONS")) { // seulement le son (AC3, 5.1, copie)
        essaiSons(video, dossier);
        QSettings().clear();
        Moteur::arreter();
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        return g_erreurs ? 1 : 0;
    }
    {
        Moteur m;
        // montage : clip entier, puis un morceau de 50 images après un espace de 25 images (fond noir)
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        m.rogner(b, false, 200);
        m.deplacer(b, 175);
        {
            // effets sur le 1er clip : l'exportation (processus à part) doit connaître nos filtres et « affine »
            Effets e;
            e.luminosite = 20;
            e.gauche = 10;
            e.anime = true;
            e.zoom = 80;
            e.zoomFin = 120;
            e.rotation = 5;
            m.reglerEffets(a, e);
        }
        const int attendu = m.duree();
        verifier(a && b && attendu == 225, QStringLiteral("montage de %1 images (225 attendues)").arg(attendu));

        // file d'exportation : pause (calcul suspendu), reprise, modifier une exportation finie, file enregistrée et rouverte
        {
            exportation::Reglages r;
            r.format = QStringLiteral("mp4");
            r.video = QStringLiteral("h264");
            r.cote = 360;
            const QSize taille = exportation::tailleExport(m.tailleImage(), m.rapportAffichage(), r);
            const QString mf = dossier.filePath(QStringLiteral("file.mlt"));
            verifier(m.enregistrerMontage(mf) && exportation::adapterTaille(mf, taille), "file : montage enregistré");
            const QStringList pr = exportation::proprietes(r, taille, m.ips());
            const QString fa = dossier.filePath(QStringLiteral("file_a.mp4")), fb = dossier.filePath(QStringLiteral("file_b.mp4"));
            const QString liste = dossier.filePath(QStringLiteral("file.pixfile"));
            QFile::remove(fa);
            QFile::remove(fb);
            auto attendre = [](const std::function<bool()> &fait, int ms) {
                QElapsedTimer c;
                c.start();
                while (!fait() && c.elapsed() < ms)
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                return fait();
            };
            FileExport f;
            const int id = f.ajouter(fa, mf, pr, QStringLiteral("Essai"), r.json());
            verifier(f.fichiersEnFile().contains(QDir::cleanPath(fa)), "file : fichier en cours connu (noms déjà pris)");
            attendre([] { return false; }, 1000);
            verifier(f.attendDemarrage() && !f.calcule() && f.tache(id)->etat == FileExport::Etat::Attente && !QFileInfo::exists(fa),
                     "file : la première exportation ne part pas toute seule");
            f.demarrer();
            verifier(f.calcule() && !f.attendDemarrage(), "file : « Démarrer » la lance");
            verifier(attendre([&] { const auto *t = f.tache(id); return t && t->image > 3; }, 60000), "file : l'exportation avance");
            f.pauser(id, true);
            const int arret = f.tache(id)->image;
            attendre([] { return false; }, 1500);
            verifier(f.tache(id)->etat == FileExport::Etat::EnPause && f.tache(id)->image <= arret + 2,
                     QStringLiteral("file : en pause, le calcul s'arrête (image %1 puis %2)").arg(arret).arg(f.tache(id)->image));
            QString err;
            verifier(f.enregistrerFile(liste, &err), "file enregistrée pendant la pause " + err);
            // la suite est notée dans un autre fichier : « liste » reste comme pendant la pause
            f.enregistrerFile(dossier.filePath(QStringLiteral("file_suite.pixfile")), &err);
            f.pauser(id, false);
            verifier(attendre([&] { return f.tache(id)->etat == FileExport::Etat::Fini; }, 120000) && QFileInfo(fa).size() > 1000,
                     "file : reprise, puis finie");
            verifier(f.modifiable(id) && f.modifier(id, fb, pr, QStringLiteral("Essai"), r.json()), "file : exportation finie modifiée");
            verifier(f.attendDemarrage(), "file vidée : la suivante attend de nouveau « Démarrer »");
            f.demarrer();
            verifier(attendre([&] { return f.tache(id)->etat == FileExport::Etat::Fini; }, 120000) && QFileInfo(fb).size() > 1000,
                     "file : refaite sous un autre nom");
            {   // finir le fichier en cours, puis arrêter ; ajout pendant le calcul ; démarrer par une exportation choisie
                FileExport h;
                QStringList noms;
                QVector<int> ids;
                for (int k = 0; k < 3; ++k) {
                    noms << dossier.filePath(QStringLiteral("file_h%1.mp4").arg(k));
                    QFile::remove(noms[k]);
                    const QString mk = dossier.filePath(QStringLiteral("file_h%1.mlt").arg(k));
                    QFile::remove(mk);
                    QFile::copy(mf, mk);
                    if (k < 2)
                        ids << h.ajouter(noms[k], mk, pr, QStringLiteral("Essai"), r.json());
                }
                auto etat = [&](int k) { return h.tache(ids[k])->etat; };
                h.demarrer(ids[1]);
                verifier(etat(1) == FileExport::Etat::EnCours && etat(0) == FileExport::Etat::Attente, "file : démarrée par la 2e");
                ids << h.ajouter(noms[2], dossier.filePath(QStringLiteral("file_h2.mlt")), pr, QStringLiteral("Essai"), r.json());
                h.finirPuisArreter();
                verifier(h.calcule() && h.finitPuisArrete(), "finir puis arrêter : le fichier en cours continue");
                verifier(attendre([&] { return etat(1) == FileExport::Etat::Fini; }, 120000) && QFileInfo(noms[1]).size() > 1000,
                         "finir puis arrêter : fichier en cours fini");
                attendre([] { return false; }, 1000);
                verifier(h.attendDemarrage() && etat(0) == FileExport::Etat::Attente && etat(2) == FileExport::Etat::Attente
                             && !QFileInfo::exists(noms[0]),
                         "finir puis arrêter : les suivantes attendent");
                h.demarrer();
                verifier(attendre([&] { return etat(0) == FileExport::Etat::Fini && etat(2) == FileExport::Etat::Fini; }, 240000),
                         "file redémarrée : les suivantes s'enchaînent");
                verifier(!h.attendDemarrage() && !h.calcule() && !h.occupe(), "file : plus rien à faire");
                QFile::remove(noms[0]); // refaire une exportation finie : même fichier, mêmes réglages, sans « Démarrer »
                verifier(h.refaisable(ids[0]) && h.refaire(ids[0]) && h.calcule() && !h.refaisable(ids[0]), "refaire : relancée aussitôt");
                h.refaire(ids[1]);
                h.annuler(ids[1]);
                verifier(etat(1) == FileExport::Etat::Annule && h.refaisable(ids[1]), "refaire : une exportation annulée peut l'être aussi");
                verifier(attendre([&] { return etat(0) == FileExport::Etat::Fini; }, 120000) && QFileInfo(noms[0]).size() > 1000,
                         "refaire : fichier écrit de nouveau");
                verifier(h.refaire(ids[1]) && attendre([&] { return etat(1) == FileExport::Etat::Fini; }, 120000),
                         "refaire : l'annulée est finie");
                // arrêter toute la file : rien n'est retiré, tout attend « Démarrer »
                QFile::remove(noms[0]);
                h.refaire(ids[0]);
                h.refaire(ids[1]);
                h.refaire(ids[2]);
                h.pauser(ids[2], true);
                verifier(attendre([&] { return h.tache(ids[0])->image > 3; }, 60000), "arrêter la file : le calcul avance");
                h.arreterFile(false);
                verifier(attendre([&] { return h.enCours() == 0; }, 20000) && h.attendDemarrage() && h.enAttente() == 3
                             && !QFileInfo::exists(noms[0]) && h.tache(ids[0])->image == 0,
                         "arrêter la file tout de suite : les 3 attendent, fichier commencé effacé");
                attendre([] { return false; }, 500);
                verifier(!h.calcule(), "arrêter la file : rien ne repart tout seul");
                h.demarrer();
                verifier(attendre([&] { return h.tache(ids[0])->image > 3; }, 60000), "file redémarrée après l'arrêt");
                h.toutPauser(true);
                h.arreterFile(true);
                verifier(h.calcule() && h.finitPuisArrete() && h.enAttente() == 2, "en pause, « finir puis arrêter » : reprise, les autres attendent");
                verifier(attendre([&] { return etat(0) == FileExport::Etat::Fini; }, 120000) && QFileInfo(noms[0]).size() > 1000
                             && h.attendDemarrage() && h.enAttente() == 2,
                         "« finir puis arrêter » : fichier fini, les 2 autres attendent");
                const QString montage0 = h.tache(ids[0])->montage;
                h.retirer(ids[0]);
                verifier(!QFileInfo::exists(montage0), "ligne retirée : son montage est effacé");
            }
            {   // file tenue à jour toute seule
                auto pause = [&](int ms) { attendre([] { return false; }, ms); };
                const QString autos = dossier.filePath(QStringLiteral("auto")), perso = dossier.filePath(QStringLiteral("perso.pixfile"));
                QDir(autos).removeRecursively();
                QFile::remove(perso);
                int numero = 0;
                auto poser = [&](FileExport &q) {
                    ++numero;
                    const QString mk = dossier.filePath(QStringLiteral("auto_%1.mlt").arg(numero));
                    const QString nk = dossier.filePath(QStringLiteral("auto_%1.mp4").arg(numero));
                    QFile::remove(mk);
                    QFile::remove(nk);
                    QFile::copy(mf, mk);
                    return q.ajouter(nk, mk, pr, QStringLiteral("Essai"), r.json());
                };
                QString f1;
                {
                    FileExport q;
                    q.activerFileAuto(autos);
                    poser(q);
                    const int b2 = poser(q);
                    pause(600);
                    f1 = q.fichierFile();
                    verifier(q.fichierAuto() && FileExport::nombreDansFile(f1) == 2, "liste automatique : écrite dès l'ajout (2)");
                    q.annuler(b2);
                    q.retirer(b2);
                    pause(600);
                    verifier(FileExport::nombreDansFile(f1) == 1, "liste automatique : exportation retirée (1)");
                    poser(q);
                    q.toutArreter(); // « Quitter et tout arrêter », sans attendre l'écriture
                }
                verifier(FileExport::nombreDansFile(f1) == 2, "« Quitter et tout arrêter » : la liste automatique garde les 2");
                FileExport q;
                q.activerFileAuto(autos);
                const auto gardees = q.filesAuto();
                verifier(gardees.size() == 1 && gardees.first().nombre == 2, "au lancement suivant : liste proposée");
                verifier(q.ouvrirFile(f1, &err) == 2 && q.fichierFile() == f1, "liste rouverte et tenue à jour " + err);
                verifier(q.ouvrirFile(f1, &err) == 0, "pas rouverte deux fois : " + err);
                {
                    FileExport z; // un autre Pixane Video
                    z.activerFileAuto(autos);
                    verifier(z.filesAuto().isEmpty(), "liste utilisée ailleurs : pas proposée");
                }
                err.clear();
                verifier(q.enregistrerFile(perso, &err) && !q.fichierAuto() && !QFileInfo::exists(f1), "fichier choisi : il remplace l'automatique " + err);
                const int c3 = poser(q);
                pause(600);
                verifier(FileExport::nombreDansFile(perso) == 3, "fichier choisi : mis à jour à l'ajout (3)");
                const QDir copies(dossier.filePath(QStringLiteral("perso-montages")));
                verifier(!copies.entryList({QStringLiteral("*.mlt")}, QDir::Files).isEmpty(), "montages gardés à côté");
                q.demarrer(c3);
                verifier(attendre([&] { return q.tache(c3)->etat == FileExport::Etat::Fini; }, 120000), "une exportation finie");
                pause(400);
                verifier(FileExport::nombreDansFile(perso) == 2, "elle sort du fichier (2 restent)");
                verifier(attendre([&] { return !q.occupe(); }, 240000), "toutes finies");
                pause(600);
                verifier(QFileInfo::exists(perso) && FileExport::nombreDansFile(perso) == 0 && !copies.exists(), "fichier choisi gardé, vide");
                verifier(q.ouvrirFile(perso, &err) == 0, "file vide : " + err);
                {   // file abîmée (un montage manque) : ouverte, mais jamais réécrite
                    FileExport x;
                    x.activerFileAuto(autos);
                    const QString ab = dossier.filePath(QStringLiteral("abimee.pixfile"));
                    const int x1 = poser(x);
                    Q_UNUSED(x1);
                    x.enregistrerFile(ab, &err);
                    QFile fa2(ab);
                    QByteArray c = fa2.open(QIODevice::ReadOnly) ? fa2.readAll() : QByteArray();
                    fa2.close();
                    QJsonObject o = QJsonDocument::fromJson(c).object();
                    QJsonArray l = o["exportations"].toArray();
                    QJsonObject manque = l.first().toObject();
                    manque["montage"] = QStringLiteral("absent.mlt");
                    l.append(manque);
                    o["exportations"] = l;
                    x.toutArreter();
                    if (fa2.open(QIODevice::WriteOnly))
                        fa2.write(QJsonDocument(o).toJson());
                    fa2.close();
                    FileExport y;
                    y.activerFileAuto(autos);
                    verifier(y.ouvrirFile(ab, &err) == 1 && y.fichierFile() != ab, "file incomplète : ouverte sans être adoptée");
                    pause(600);
                    verifier(FileExport::nombreDansFile(ab) == 2, "file incomplète : fichier pas touché");
                    const int y1 = y.taches().first().id;
                    y.annuler(y1);
                    y.retirer(y1);
                    pause(600);
                }
                {   // fichier automatique : effacé quand tout est fini
                    FileExport w;
                    w.activerFileAuto(autos);
                    const int d1 = poser(w);
                    pause(600);
                    const QString f2 = w.fichierFile();
                    w.demarrer();
                    verifier(!f2.isEmpty() && attendre([&] { return w.tache(d1)->etat == FileExport::Etat::Fini; }, 120000), "liste automatique : finie");
                    pause(600);
                    verifier(!QFileInfo::exists(f2) && w.fichierFile().isEmpty()
                                 && QDir(autos).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty(),
                             "liste automatique effacée, rien ne traîne");
                }
                {   // reprise après une fermeture : le même fichier continue
                    const QString listes = dossier.filePath(QStringLiteral("listes"));
                    QDir(listes).removeRecursively();
                    {
                        FileExport u;
                        u.activerListe(listes);
                        u.activerFileAuto(autos);
                        poser(u);
                        u.garderPourPlusTard();
                    }
                    const auto l = QDir(listes).entryInfoList({QStringLiteral("liste-*.json")}, QDir::Files);
                    FileExport u;
                    u.activerFileAuto(autos);
                    const auto avant = u.filesAuto();
                    const QString f3 = avant.isEmpty() ? QString() : avant.first().fichier;
                    verifier(l.size() == 1 && !f3.isEmpty() && u.reprendre(l.first().absoluteFilePath()) == 1 && u.fichierFile() == f3,
                             "reprise au démarrage : la même liste continue");
                    pause(600);
                    verifier(FileExport::nombreDansFile(f3) == 1 && QDir(autos).entryList({QStringLiteral("*.pixfile")}).size() == 1,
                             "reprise au démarrage : un seul fichier, pas de double");
                }
            }
            FileExport g;
            const int n = g.ouvrirFile(liste, &err);
            verifier(n == 1 && !g.taches().isEmpty() && g.taches().first().etat == FileExport::Etat::EnPause
                         && g.taches().first().reglages.value("video").toString() == "h264",
                     QStringLiteral("file rouverte : %1 exportation, en pause comme enregistrée, réglages gardés").arg(n));
            QFile::remove(fa);
            g.toutPauser(false);
            verifier(attendre([&] { return g.taches().first().etat == FileExport::Etat::Fini; }, 120000) && QFileInfo(fa).size() > 1000,
                     "file rouverte : finie");
        }

        // un export : enregistre le montage, adapte la taille, lance pixane-export, relit le résultat
        auto essayer = [&](Moteur &mo, const QString &nom, const exportation::Reglages &r, int total) {
            const QString montage = dossier.filePath(nom + ".mlt");
            const bool suite = exportation::suiteImages(r);
            const QString sortie = suite ? QDir(dossier.filePath(nom)).filePath(QStringLiteral("img_%05d.png"))
                                         : dossier.filePath(nom + "." + exportation::extension(r));
            if (suite) {
                QDir(dossier.filePath(nom)).removeRecursively();
                QDir().mkpath(dossier.filePath(nom));
            }
            QFile::remove(sortie);
            exportation::Reglages rr = r;
            if (rr.cote == 0 && !rr.video.isEmpty())
                rr.cote = 720; // plus rapide
            const QSize taille = exportation::tailleExport(mo.tailleImage(), mo.rapportAffichage(), rr);
            bool ok = mo.enregistrerMontage(montage) && exportation::adapterTaille(montage, taille);
            QElapsedTimer chrono;
            chrono.start();
            QString journal;
            const int code = ok ? exporter(montage, sortie, exportation::proprietes(rr, taille, mo.ips()), journal) : -2;
            bool juste = false;
            QString infos;
            if (suite) {
                const int n = int(QDir(dossier.filePath(nom)).entryList({"*.png"}, QDir::Files).size());
                const InfosMedia i = mo.analyser(QDir(dossier.filePath(nom)).filePath("img_00001.png"));
                juste = code == 0 && std::abs(n - total) <= 1 && i.largeur == taille.width() && i.hauteur == taille.height();
                infos = QStringLiteral("%1 images PNG de %2 × %3").arg(n).arg(i.largeur).arg(i.hauteur);
            } else {
                const InfosMedia i = mo.analyser(sortie);
                const double secondes = i.ips > 0 ? i.duree / i.ips : i.duree / mo.ips();
                const bool video = !rr.video.isEmpty();
                const bool son = !rr.son.isEmpty();
                juste = code == 0 && i.valide && std::abs(secondes - total / mo.ips()) <= 0.12
                        && (!video || (i.largeur == taille.width() && i.hauteur == taille.height()))
                        && video == !i.codecVideo.isEmpty() && son == !i.codecAudio.isEmpty();
                infos = QStringLiteral("%1 s, %2 × %3, %4 / %5, %6 Ko")
                            .arg(secondes, 0, 'f', 2)
                            .arg(i.largeur)
                            .arg(i.hauteur)
                            .arg(i.codecVideo.isEmpty() ? "-" : i.codecVideo, i.codecAudio.isEmpty() ? "-" : i.codecAudio)
                            .arg(QFileInfo(sortie).size() / 1024);
            }
            verifier(juste, QStringLiteral("%1 [%2] : code %3, %4, %5 s")
                                .arg(nom, exportation::resume(rr))
                                .arg(code)
                                .arg(infos)
                                .arg(chrono.elapsed() / 1000.0, 0, 'f', 1));
            if (!juste && !journal.isEmpty())
                std::printf("        %s\n", qPrintable(journal.trimmed().replace('\n', "\n        ")));
            QFile::remove(montage);
        };

        // 1) chaque préréglage fourni, sur le montage complet
        for (const auto &p : exportation::prereglages())
            essayer(m, p.cle, p.r, attendu);

        // 2) toutes les combinaisons format / codec vidéo / codec son / calcul, sur un montage court (2 s)
        Moteur court;
        const int c1 = court.ajouterALaFin(video);
        court.rogner(c1, false, 50);
        for (const auto &f : exportation::formats()) {
            exportation::Reglages r;
            r.format = f.cle;
            r.qualite = 60;
            r.cote = 480;
            for (const QString &v : f.videos.isEmpty() ? QStringList{QString()} : f.videos) {
                QStringList materiels{"auto"};
                if (v == "h264")
                    materiels = {"nvidia", "intel", "processeur"};
                else if (v == "h265")
                    materiels = {"nvidia", "intel"};
                for (const QString &mat : materiels) {
                    r.video = v;
                    r.materiel = mat;
                    r.son = f.sons.value(0);
                    if ((mat == "nvidia" && !exportation::nvencDisponible())
                        || (mat == "intel" && !exportation::qsvDisponible()))
                        continue;
                    essayer(court, QStringLiteral("c-%1-%2-%3").arg(f.cle, v.isEmpty() ? "son" : v, mat), r, 50);
                }
            }
            r.video = f.videos.value(0);
            r.materiel = "auto";
            for (const QString &s : f.sons.mid(1)) {
                r.son = s;
                essayer(court, QStringLiteral("c-%1-son-%2").arg(f.cle, s), r, 50);
            }
        }
        {
            // débit fixe, ProRes 4444, mono 44,1 kHz, sans son, taille personnalisée
            exportation::Reglages r;
            r.debit = 4;
            r.materiel = "processeur";
            essayer(court, "c-debit-openh264", r, 50);
            r.materiel = "auto";
            essayer(court, "c-debit-auto", r, 50);
            r = exportation::Reglages();
            r.format = "mov";
            r.video = "prores";
            r.variante = 4;
            r.son = "pcm16";
            r.canaux = 1;
            r.frequence = 44100;
            essayer(court, "c-prores4444-mono", r, 50);
            r = exportation::Reglages();
            r.son.clear();
            r.cote = -3;
            r.perso = QSize(640, 640);
            essayer(court, "c-sans-son-640", r, 50);
        }
        {
            // préréglage à soi : enregistré, relu, supprimé
            exportation::Reglages r;
            r.format = "mkv";
            r.video = "vp9";
            r.son = "opus";
            exportation::enregistrerPrereglage(QStringLiteral("Essai Pixane"), r);
            const auto p = exportation::prereglage(QStringLiteral("perso:Essai Pixane"));
            verifier(p.perso && p.r.video == "vp9" && p.r.son == "opus", "préréglage à soi enregistré et relu");
            exportation::supprimerPrereglage(QStringLiteral("Essai Pixane"));
            verifier(exportation::mesPrereglages().isEmpty(), "préréglage à soi supprimé");
            // codec impossible dans un format : corrigé
            QJsonObject o = r.json();
            o["format"] = "webm";
            o["video"] = "h264";
            o["son"] = "aac";
            const auto c = exportation::Reglages::depuis(o);
            verifier(c.video == "vp9" && c.son == "opus", "WebM avec H.264 / AAC : remplacés par VP9 / Opus");
        }
        court.pause();
        m.pause();
        essaiSons(video, dossier);
    }
    QSettings().clear();
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
