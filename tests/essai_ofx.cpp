// Essai des plugins OpenFX : build\essai_ofx.exe [image] [dossier de sortie]
// Liste les plugins trouvés (OFX_PLUGIN_PATH + dossier OpenFX de Windows) et applique chacun, réglages par défaut,
// à l'image (ou à une image d'essai) à deux tailles ; images écrites dans le dossier si donné.
#include "../src/effets_image.h"
#include "../src/ofx_hote.h"

#include <QGuiApplication>
#include <QDir>
#include <QImage>
#include <QPainter>

#include <cstdio>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QImage base;
    if (argc > 1)
        base.load(QString::fromLocal8Bit(argv[1]));
    if (base.isNull()) {
        base = QImage(640, 360, QImage::Format_RGBA8888);
        QPainter p(&base);
        QLinearGradient g(0, 0, 640, 360);
        g.setColorAt(0, QColor(30, 60, 140));
        g.setColorAt(1, QColor(230, 150, 60));
        p.fillRect(base.rect(), g);
    }
    base = base.convertToFormat(QImage::Format_RGBA8888);
    const QString sortie = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString();
    if (!sortie.isEmpty())
        QDir().mkpath(sortie);
    int erreurs = 0;
    for (const ofx::Plugin &pl : ofx::plugins()) {
        std::printf("%s (%s) [%s]\n", pl.libelle.c_str(), pl.id.c_str(), pl.groupe.c_str());
        for (const ofx::Parametre &q : pl.parametres)
            std::printf("   %s « %s » x%d %g..%g\n", q.nom.c_str(), q.libelle.c_str(), q.dimensions, q.min, q.max);
        const std::string id = std::string(ofx::PREFIXE) + pl.id;
        for (int taille : {1, 2}) {
            QImage im = base.scaled(base.width() / taille, base.height() / taille);
            const QColor avant = im.pixelColor(im.width() / 2, im.height() / 2);
            const bool ok = effets::appliquer(id, im.bits(), im.width(), im.height(), effets::valeursParDefaut(id), taille == 2 ? 0.8 : 0, 1);
            const QColor apres = im.pixelColor(im.width() / 2, im.height() / 2);
            std::printf("   %dx%d : %s, centre %d %d %d -> %d %d %d\n", im.width(), im.height(), ok ? "OK" : "ÉCHEC", avant.red(),
                        avant.green(), avant.blue(), apres.red(), apres.green(), apres.blue());
            erreurs += !ok;
            if (!sortie.isEmpty())
                im.save(sortie + QStringLiteral("/%1-%2.png").arg(QString::fromStdString(pl.id)).arg(im.width()));
        }
    }
    std::printf("%d plugin(s), %d échec(s)\n", int(ofx::plugins().size()), erreurs);
    return erreurs ? 1 : 0;
}
