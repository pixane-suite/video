// Langues de la Suite Pixane (même fichier dans Pixane Video et Pixane Motion, même principe que Pixane Photo) :
// le texte français écrit dans le code sert de clé ; tr("Importer…") donne « Import… » en anglais.
// Les traductions sont dans ressources/langues/<code>.json ({"texte français": "traduction"}), intégrées au programme.
// Un même mot français avec deux sens se distingue par une précision : tr(texte, précision) a pour clé
// « texte|précision » dans le fichier json.
//
// Autres langues (traduites par les utilisateurs, comme TwinPanel) : la liste se remplit avec les fichiers présents ;
// une langue incomplète est proposée quand même (« Nederlands — 87 % ») ; un texte qu'elle n'a pas s'affiche en
// anglais, puis en français. Une traduction n'est gardée que si elle a les mêmes repères %1, %2, %n que le
// français (sinon le texte s'affiche en anglais). Un traducteur peut charger son fichier pour l'essayer : il est rangé
// dans un dossier « traductions » à côté des réglages (%LOCALAPPDATA%\Pixane\traductions\<réglages>), sur ce PC seulement.
#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class QCoreApplication;

namespace langue {

inline const QString AUTO = QStringLiteral("auto");

struct Info
{
    QString code;      // « fr », « en », « nl », « pt-BR »
    QString nom;       // dans sa propre langue : « Nederlands »
    int pourcent = 100; // part des textes traduits
    bool essai = false; // chargée par un traducteur (dossier « traductions »), pas livrée avec le logiciel
};

// Langues proposées : français, anglais, celles livrées, puis celles chargées pour essai.
QList<Info> disponibles();
// Codes des langues proposées, et le nom de chacune écrit dans sa langue.
QStringList codes();
QString nom(const QString &code);
// « Nederlands — 87 % (traduction en essai) »
QString libelle(const Info &l);

// Code de langue réel : « nl », « pt-BR » (rien qui ressemble à un chemin).
bool codeValable(const QString &code);
// Toutes les langues qu'on peut traduire (sauf le français et l'anglais), triées par leur nom.
QList<Info> languesATraduire();

// Langue de Windows si le logiciel la connaît (« fr-BE » donne « fr »), sinon l'anglais.
QString langueSysteme();

// reglage : « auto » ou un code. Installe les traductions (les nôtres et celles de Qt) et renvoie la
// langue retenue. À appeler avant de créer les fenêtres (après le nom de l'application : dossier des essais).
QString installer(QCoreApplication &app, const QString &reglage);

QString actuelle();
// Texte français d'un texte affiché dans la langue de l'interface (sans « & ») ; le texte lui-même s'il est inconnu
QString francais(const QString &affiche);

// --- pour les traducteurs
// Toutes les traductions anglaises (référence : clé = texte français).
const QHash<QString, QString> &anglais();
// Traductions d'une langue : celle chargée pour essai si elle existe, sinon celle livrée (nettoyées).
QHash<QString, QString> charger(const QString &code);
// Ne garde que les traductions utilisables : texte connu, non vide, mêmes repères que le français ; les espaces du
// début et de la fin du français sont remis.
QHash<QString, QString> nettoyer(const QHash<QString, QString> &textes);
// Mêmes repères %1, %2, %L1, %n des deux côtés.
bool memesReperes(const QString &francais, const QString &traduit);
int pourcent(const QHash<QString, QString> &textes);
// Dossier des traductions en essai, et fichier d'une langue dedans.
QString dossierEssais();
QString fichierEssai(const QString &code);

} // namespace langue
