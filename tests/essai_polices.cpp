// « Ajouter une police… » : essai dans un dossier à part, rien n'est installé dans Windows.
// Usage : essai_polices <fichiers… : Lobster.ttf, Pacifico.ttf, Lobster_Two.zip, Faux.ttf>
#include "../src/installation_polices.h"
#include "../src/polices_chaud.h"

#include <QApplication>
#include <QDir>
#include <QFontDatabase>
#include <QTemporaryDir>

#include <cstdio>

static int g_erreurs = 0;
static void verifier(bool ok, const char *quoi)
{
    std::printf("%s %s\n", ok ? "OK    " : "ERREUR", quoi);
    g_erreurs += !ok;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir d;
    const QString la = d.filePath(QStringLiteral("pas encore là"));
    SurveillancePolices s(nullptr, {la}); // dossier créé plus tard, comme la première fois sur un PC neuf
    const QStringList l = app.arguments().mid(1);
    auto b = installpolices::installer(l, la);
    std::printf("        %s : %d nouvelles, %d déjà là, %d refusés\n", qPrintable(b.familles.join(", ")), b.nouvelles, b.deja, b.refuses);
    verifier(b.nouvelles == 5 && b.deja == 0 && b.refuses == 1, "2 fichiers et un zip de 3 polices ajoutés, faux fichier refusé");
    const QStringList f = s.verifier();
    verifier(f.contains(QStringLiteral("Lobster")) && f.contains(QStringLiteral("Pacifico")) && f.contains(QStringLiteral("Lobster Two"))
                 && QFontDatabase::families().contains(QStringLiteral("Pacifico")), "dans les listes tout de suite");
    b = installpolices::installer(l, la);
    verifier(b.nouvelles == 0 && b.deja == 5 && b.refuses == 1, "ajoutées une deuxième fois : pas de double");
    QFile::copy(l[1], d.filePath(QStringLiteral("Lobster.ttf"))); // une autre police sous le même nom
    b = installpolices::installer({d.filePath(QStringLiteral("Lobster.ttf"))}, la);
    verifier(b.nouvelles == 1 && QFile::exists(la + QStringLiteral("/Lobster (2).ttf")), "même nom, autre police : rien d'écrasé");
    verifier(installpolices::installer({d.filePath("absent.ttf")}, la).refuses == 1, "fichier absent : refusé");
    std::printf("%d erreur(s)\n", g_erreurs);
    return g_erreurs != 0;
}
