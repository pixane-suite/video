#include "autres_logiciels.h"

#include <QFileInfo>
#include <QHash>
#include <QMessageBox>
#include <QPair>

QString autres_logiciels::conseil(const QString &chemin)
{
    const QString ext = QFileInfo(chemin).suffix().toLower();
    const QList<QPair<QStringList, QString>> liste{
        {{"prproj"},
         QObject::tr("Projet de Premiere Pro : son format n'est pas publié. Dans Premiere, choisissez Fichier > Exporter > Final Cut Pro XML ; puis ici, Fichier > Importer un montage.")},
        {{"aep", "aepx", "aet"},
         QObject::tr("Projet d'After Effects : il ne s'ouvre que dans After Effects. Exportez-y l'animation en vidéo (ProRes 4444 garde la transparence) ou en Lottie (.json), puis importez ce fichier.")},
        {{"mogrt", "ffx"},
         QObject::tr("Modèle ou préréglage d'After Effects ou de Premiere : il ne marche que dans ces logiciels.")},
        {{"aex", "prm"},
         QObject::tr("Plugin d'After Effects ou de Premiere : il ne marche que dans ces logiciels. Demandez à son éditeur s'il existe une version OpenFX.")},
        {{"jsx", "jsxbin", "zxp"},
         QObject::tr("Script ou panneau d'un logiciel d'Adobe : il commande ce logiciel et ne marche que dedans.")},
        {{"xml", "edl"},
         QObject::tr("Montage venu d'un autre logiciel : ouvrez-le par Fichier > Importer un montage.")},
        {{"fcpxml"},
         QObject::tr("Ce XML récent de Final Cut Pro n'est pas pris en charge. Si le logiciel le propose, exportez le montage en « Final Cut Pro 7 XML » (.xml) ou en EDL, puis ouvrez-le par Fichier > Importer un montage.")},
        {{"drp", "dra", "drt", "veg", "vf", "kdenlive", "mlt", "osp"},
         QObject::tr("Projet d'un autre logiciel de montage : il ne s'ouvre que dans ce logiciel. S'il le propose, exportez le montage en Final Cut Pro XML ou en EDL, puis ouvrez-le par Fichier > Importer un montage ; sinon, exportez une vidéo.")},
        {{"xcf", "kra", "ora", "afphoto", "afdesign", "af", "ai", "eps", "cdr", "svg", "svgz", "psb", "clip", "procreate"},
         QObject::tr("Image d'un logiciel de dessin, dans un format que Pixane Video ne lit pas. Enregistrez-la en PNG : la transparence est gardée.")},
        {{"piximg"},
         QObject::tr("Projet de Pixane Photo : enregistrez l'image en PNG dans Pixane Photo (la transparence est gardée), puis importez-la.")},
        {{"srt"},
         QObject::tr("Sous-titres : ouvrez-les par Sous-titres > Importer des sous-titres (.srt).")},
        {{"vtt", "ass", "ssa"},
         QObject::tr("Pixane Video lit les sous-titres au format .srt : convertissez ce fichier en .srt.")},
        {{"cube"},
         QObject::tr("Table de couleurs (LUT) : choisissez un clip, puis le bouton « LUT (.cube)… » de l'étalonnage, dans PROPRIÉTÉS.")},
    };
    for (const auto &[extensions, texte] : liste)
        if (extensions.contains(ext))
            return texte;
    return {};
}

QStringList autres_logiciels::trier(QWidget *parent, const QStringList &chemins)
{
    QStringList reste, raisons;
    QHash<QString, QStringList> noms; // une raison par sorte, même pour dix fichiers
    for (const QString &c : chemins) {
        const QString r = conseil(c);
        if (r.isEmpty()) {
            reste << c;
            continue;
        }
        if (!noms.contains(r))
            raisons << r;
        noms[r] << QFileInfo(c).fileName();
    }
    if (raisons.isEmpty())
        return reste;
    QStringList textes;
    for (const QString &r : std::as_const(raisons)) {
        const QStringList n = noms.value(r);
        textes << (n.size() > 3 ? n.mid(0, 3).join(QStringLiteral(", ")) + QStringLiteral("…") : n.join(QStringLiteral(", ")))
                      + QLatin1Char('\n') + r;
    }
    auto *b = new QMessageBox(QMessageBox::Information, QObject::tr("Fichier d'un autre logiciel"),
                              textes.join(QStringLiteral("\n\n")), QMessageBox::Ok, parent);
    b->setObjectName(QStringLiteral("autres_logiciels"));
    b->setTextFormat(Qt::PlainText); // un nom de fichier n'est jamais lu comme du HTML
    b->setInformativeText(QObject::tr("Liste complète : Aide > Guide de Pixane Video, « Fichiers d'autres logiciels »."));
    b->setAttribute(Qt::WA_DeleteOnClose);
    b->open(); // sans attendre : les autres fichiers sont importés tout de suite
    return reste;
}
