// Pixane Video — logiciel de montage vidéo de la Suite Pixane.
// Licence Pixane 1.3 (voir LICENSE).

#include "fenetre.h"
#include "langue.h"
#include "moteur.h"
#include "theme.h"

#include <QApplication>
#include <QMessageBox>
#include <QSettings>

#include <clocale>
#include <memory>

namespace {

// Taille de toute l'interface (Affichage > Taille de l'interface) : facteur donné à Qt avant de créer
// l'application (QT_SCALE_FACTOR), en plus de la mise à l'échelle de Windows. Même façon de faire que Pixane Photo :
// un QT_SCALE_FACTOR hérité d'un Pixane qui se relance (marqué par PIXANE_ECHELLE) est remplacé par le réglage ;
// un autre (mis à la main) est respecté.
void echelleInterface()
{
    const QByteArray heritee = qgetenv("QT_SCALE_FACTOR");
    if (!heritee.isEmpty() && heritee == qgetenv("PIXANE_ECHELLE"))
        qunsetenv("QT_SCALE_FACTOR");
    qunsetenv("PIXANE_ECHELLE");
    if (!qgetenv("QT_SCALE_FACTOR").isEmpty())
        return;
    bool ok = false;
    const int pc = QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Pixane"),
                             QStringLiteral("Pixane Video"))
                       .value("echelle_interface", 100)
                       .toInt(&ok);
    if (ok && pc != 100 && pc >= 50 && pc <= 300) {
        const QByteArray facteur = QByteArray::number(pc / 100.0, 'g', 4);
        qputenv("QT_SCALE_FACTOR", facteur);
        qputenv("PIXANE_ECHELLE", facteur);
    }
}

} // namespace

int main(int argc, char *argv[])
{
    echelleInterface();
    QApplication app(argc, argv);
    // réglages dans le registre : HKCU\Software\Pixane\Pixane Video
    QApplication::setOrganizationName(QStringLiteral("Pixane"));
    QApplication::setApplicationName(QStringLiteral("Pixane Video"));
    QApplication::setApplicationVersion(QStringLiteral(PIXANE_VERSION));
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    std::setlocale(LC_NUMERIC, "C"); // MLT lit les nombres avec un point décimal
    // la langue est choisie avant de créer les fenêtres (Affichage > Langue ; « auto » = langue de Windows)
    langue::installer(app, QSettings().value("langue", langue::AUTO).toString());

    theme::appliquer(app, theme::modeDepuisNom(QSettings().value("affichage/theme", "auto").toString()));

    if (!Moteur::demarrer()) {
        QMessageBox::critical(nullptr, QStringLiteral("Pixane Video"),
                              QObject::tr("Le moteur vidéo (MLT) n'a pas pu démarrer : il manque des fichiers à côté "
                                          "du programme (dossiers lib\\mlt et share\\mlt)."));
        return 1;
    }
    int code = 0;
    {
        auto fenetre = std::make_unique<Fenetre>();
        fenetre->show();
        fenetre->importer(QApplication::arguments().mid(1));
        code = app.exec();
    } // la fenêtre (et la lecture) s'arrête avant MLT
    Moteur::arreter();
    return code;
}
