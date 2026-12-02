// Planches d'exemples des effets Pixane et temps de calcul en 1920×1080 :
//   build\essai_effets.exe <vidéo ou image> <seconde> <dossier de sortie>
#include "../src/effets_image.h"
#include "../src/effets_noms.h"

#include <Mlt.h>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <cstdio>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc < 4) {
        std::printf("essai_effets <vidéo ou image> <seconde> <dossier>\n");
        return 2;
    }
    if (QString(argv[1]) == "--videos" && argc >= 5) {
        // une courte vidéo par effet (réglages par défaut), encodée par pixane-export : --videos <vidéo> <seconde> <dossier> [effets]
        const QString video = QFileInfo(QString::fromLocal8Bit(argv[2])).absoluteFilePath(), sortie = QString::fromLocal8Bit(argv[4]);
        QDir().mkpath(sortie);
        const int debut = int(QString(argv[3]).toDouble() * 25), duree = 5 * 25;
        const QString exporteur = QCoreApplication::applicationDirPath() + "/pixane-export.exe";
        int n = 0;
        for (const effets::Definition &d : effets::catalogue()) {
            if (argc >= 6 && !QString(argv[5]).split(',').contains(d.id))
                continue;
            const QString montage = sortie + "/" + d.id + ".mlt";
            QFile f(montage);
            if (!f.open(QIODevice::WriteOnly))
                return 4;
            const std::string pile = effets::ecrirePile({{d.id, effets::valeursParDefaut(d.id)}});
            f.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?><mlt><profile width=\"1920\" height=\"1080\" progressive=\"1\" "
                                   "sample_aspect_num=\"1\" sample_aspect_den=\"1\" display_aspect_num=\"16\" display_aspect_den=\"9\" "
                                   "frame_rate_num=\"25\" frame_rate_den=\"1\" colorspace=\"709\"/>"
                                   "<producer id=\"p\" in=\"%1\" out=\"%2\"><property name=\"resource\">%3</property>"
                                   "<filter><property name=\"mlt_service\">pixane_pile</property><property name=\"pile\">%4</property></filter>"
                                   "</producer></mlt>")
                        .arg(debut).arg(debut + duree - 1).arg(video.toHtmlEscaped(), QString::fromStdString(pile))
                        .toUtf8());
            f.close();
            QProcess pr;
            pr.start(exporteur, {montage, sortie + "/" + EffetsNoms::effet(d.id).replace('/', '-') + ".mp4", "f=mp4", "vcodec=h264_nvenc",
                                 "cq=19", "an=1"});
            pr.waitForFinished(600000);
            QFile::remove(montage);
            std::printf("%-16s %s\n", d.id, pr.exitCode() == 0 ? "ok" : "ÉCHEC");
            n += pr.exitCode() == 0;
        }
        std::printf("%d vidéo(s)\n", n);
        return 0;
    }
    const QString source = QString::fromLocal8Bit(argv[1]), dossier = QString::fromLocal8Bit(argv[3]);
    QDir().mkpath(dossier);
    QImage base(source);
    if (base.isNull()) {
        Mlt::Factory::init();
        Mlt::Profile profil("atsc_1080p_25");
        Mlt::Producer p(profil, source.toUtf8().constData());
        if (!p.is_valid())
            return 3;
        profil.from_producer(p);
        profil.set_width(1920);
        profil.set_height(1080);
        p.seek(int(QString(argv[2]).toDouble() * profil.fps()));
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        mlt_image_format fmt = mlt_image_rgba;
        int l = 1920, h = 1080;
        const uint8_t *img = f->get_image(fmt, l, h);
        base = QImage(img, l, h, QImage::Format_RGBA8888).copy();
    }
    base = base.convertToFormat(QImage::Format_RGBA8888).scaled(1920, 1080, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
               .copy(0, 0, 1920, 1080);
    const QImage petite = base.scaled(640, 360, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    base.save(dossier + "/origine.png");

    int erreurs = 0;
    for (const QString &cat : EffetsNoms::categories()) {
        QVector<QPair<QString, QImage>> cases{{EffetsNoms::effet("origine") == "origine" ? QStringLiteral("(image d'origine)") : "", petite}};
        for (const effets::Definition &d : effets::catalogue()) {
            if (cat != QLatin1String(d.categorie))
                continue;
            QImage im = petite.copy();
            if (!effets::appliquer(d.id, im.bits(), im.width(), im.height(), {}, 1.3, 7))
                ++erreurs;
            // temps en grande taille
            QImage grand = base.copy();
            QElapsedTimer t;
            t.start();
            effets::appliquer(d.id, grand.bits(), grand.width(), grand.height(), {}, 1.3, 7);
            const qint64 ms = t.elapsed();
            std::printf("%-16s %5lld ms en 1920x1080\n", d.id, ms);
            grand.save(dossier + "/" + d.id + ".jpg", "JPG", 90);
            cases.append({EffetsNoms::effet(d.id), im});
        }
        const int col = 3, cl = 640, ch = 360, marge = 12, texte = 34;
        const int lignes = (cases.size() + col - 1) / col;
        QImage planche(col * cl + (col + 1) * marge, lignes * (ch + texte + marge) + marge, QImage::Format_RGB32);
        planche.fill(QColor(30, 30, 36));
        QPainter pe(&planche);
        QFont police("Segoe UI", 15);
        police.setBold(true);
        pe.setFont(police);
        pe.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < cases.size(); ++i) {
            const int x = marge + (i % col) * (cl + marge), y = marge + (i / col) * (ch + texte + marge);
            pe.drawImage(x, y, cases[i].second);
            pe.setPen(QColor(235, 235, 245));
            pe.drawText(QRect(x, y + ch, cl, texte), Qt::AlignCenter, cases[i].first);
        }
        pe.end();
        planche.save(dossier + "/planche-" + cat + ".png");
    }
    // pile : écrire puis relire
    const auto pile = effets::lirePile(effets::ecrirePile({{"lueur", {60, 30, 80.5}}, {"miroir", {3}}}));
    if (pile.size() != 2 || pile[0].valeurs.size() != 3 || pile[0].valeurs[2] != 80.5 || pile[1].id != "miroir")
        ++erreurs;
    std::printf(erreurs ? "ERREURS : %d\n" : "TOUT EST JUSTE\n", erreurs);
    return erreurs ? 1 : 0;
}
