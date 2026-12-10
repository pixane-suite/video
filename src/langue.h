// Langues de Pixane Video (même principe que Pixane Photo) :
// le texte français écrit dans le code sert de clé ; tr("Importer…") donne « Import… » en anglais.
// Les traductions sont dans ressources/langues/<code>.json ({"texte français": "traduction"}).
// Un texte absent du fichier reste en français (outils/essai_langues.py signale les oublis).
// Un même mot français avec deux sens se distingue par une précision : tr(texte, précision) a pour clé
// « texte|précision » dans le fichier json.
#pragma once

#include <QString>
#include <QStringList>

class QApplication;

namespace langue {

inline const QString AUTO = QStringLiteral("auto");

// Codes des langues connues, et le nom de chacune écrit dans sa langue.
QStringList codes();
QString nom(const QString &code);

// Langue de Windows si Pixane Video la connaît, sinon l'anglais.
QString langueSysteme();

// reglage : « auto », « fr » ou « en ». Installe les traductions (les nôtres et celles de Qt) et renvoie la
// langue retenue. À appeler avant de créer les fenêtres.
QString installer(QApplication &app, const QString &reglage);

QString actuelle();
// Texte français d'un texte affiché dans la langue de l'interface (sans « & ») ; le texte lui-même s'il est inconnu
QString francais(const QString &affiche);

} // namespace langue
