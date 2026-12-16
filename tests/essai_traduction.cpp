// Essais des langues traduites par les utilisateurs (comme TwinPanel) : codes, repères %1 / %n, nettoyage,
// classeur .xlsx écrit puis relu, classeur « réenregistré par Excel ou LibreOffice » (textes partagés, mis en forme,
// colonnes sautées), DTD refusée, traduction en essai (dossier à part), texte absent -> anglais, aidants.
// Usage : essai_traduction.exe   (réglages et dossier d'essai à part : « Pixane-essais-traduction »)
#include "../src/aidants.h"
#include "../src/classeur_traduction.h"
#include "../src/langue.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtCore/private/qzipwriter_p.h>

#include <cstdio>

static int g_erreurs = 0;

static void verifier(bool ok, const char *quoi)
{
    if (!ok) {
        ++g_erreurs;
        std::printf("ERREUR : %s\n", quoi);
    }
}

static void zip(const QString &chemin, const QList<QPair<QString, QByteArray>> &parties)
{
    QZipWriter z(chemin);
    for (const auto &p : parties)
        z.addFile(p.first, p.second);
    z.close();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Pixane-essais-traduction"));
    const QHash<QString, QString> &en = langue::anglais();
    verifier(en.size() > 500, "anglais chargé");
    // vérification par un autre outil (openpyxl) : « ecrire <fichier.xlsx> » ou « lire <fichier.xlsx> »
    if (argc == 3 && QByteArray(argv[1]) == "ecrire") {
        const QString e = classeur::ecrire(QString::fromLocal8Bit(argv[2]), QStringLiteral("nl"), QStringLiteral("Pixane Video"), en,
                                           {{QStringLiteral("Annuler"), QStringLiteral("Annuleren")}});
        std::printf("%s\n", e.isEmpty() ? "écrit" : qPrintable(e));
        return e.isEmpty() ? 0 : 1;
    }
    if (argc == 3 && QByteArray(argv[1]) == "lire") {
        const classeur::Lu lu = classeur::lire(QString::fromLocal8Bit(argv[2]));
        QJsonObject o;
        for (auto it = lu.textes.begin(); it != lu.textes.end(); ++it)
            o.insert(it.key(), it.value());
        std::printf("%s\n", QJsonDocument(QJsonObject{{QStringLiteral("code"), lu.code}, {QStringLiteral("erreur"), lu.erreur},
                                                     {QStringLiteral("textes"), o}}).toJson(QJsonDocument::Compact).constData());
        return 0;
    }

    // codes de langue
    for (const char *c : {"nl", "de", "pt-BR", "zh-TW", "es-MX"})
        verifier(langue::codeValable(QString::fromLatin1(c)), c);
    for (const char *c : {"", "NL", "nl-br", "xx", "../nl", "C:", "nl/../de", "zz-ZZ", "english"})
        verifier(!langue::codeValable(QString::fromLatin1(c)), c);
    verifier(langue::nom(QStringLiteral("nl")) == QStringLiteral("Nederlands"), "nom néerlandais");
    verifier(langue::nom(QStringLiteral("de")) == QStringLiteral("Deutsch"), "nom allemand");
    const auto aTraduire = langue::languesATraduire();
    bool nl = false, fr = false;
    for (const auto &l : aTraduire) {
        nl |= l.code == QLatin1String("nl");
        fr |= l.code == QLatin1String("fr") || l.code == QLatin1String("en");
    }
    verifier(aTraduire.size() > 100 && nl && !fr, "langues à traduire");

    // repères
    verifier(langue::memesReperes(QStringLiteral("%1 fichier(s)"), QStringLiteral("%1 bestand(en)")), "repère %1");
    verifier(langue::memesReperes(QStringLiteral("%1 sur %2"), QStringLiteral("%2 van %1")), "repères inversés");
    verifier(langue::memesReperes(QStringLiteral("%L1 Mo"), QStringLiteral("%1 MB")), "repère %L1");
    verifier(!langue::memesReperes(QStringLiteral("%1 sur %2"), QStringLiteral("%1 van")), "repère perdu");
    verifier(!langue::memesReperes(QStringLiteral("%1"), QStringLiteral("%1 %3")), "repère en trop");
    verifier(langue::memesReperes(QStringLiteral("100 % (normale)|précision"), QStringLiteral("100 % (normaal)")),
             "pour cent seul");

    // nettoyage : texte inconnu, vide, repères abîmés écartés ; espaces du français remis
    QString avecEspace, avecRepere;
    for (auto it = en.begin(); it != en.end(); ++it) {
        if (avecEspace.isEmpty() && it.key().startsWith(QLatin1Char(' ')) && !it.key().contains(QLatin1Char('%')))
            avecEspace = it.key();
        if (avecRepere.isEmpty() && it.key().contains(QStringLiteral("%1")) && !it.key().contains(QStringLiteral("%2"))
            && !it.key().contains(QStringLiteral("%n")))
            avecRepere = it.key();
    }
    verifier(!avecEspace.isEmpty() && !avecRepere.isEmpty(), "textes d'exemple trouvés");
    QHash<QString, QString> brut{{avecEspace, QStringLiteral("vertaald")},
                                 {avecRepere, QStringLiteral("zonder repère")},
                                 {QStringLiteral("texte inconnu du logiciel"), QStringLiteral("x")},
                                 {QStringLiteral("Annuler"), QStringLiteral("   ")}};
    const auto propre = langue::nettoyer(brut);
    verifier(propre.size() == 1 && propre.value(avecEspace) == QStringLiteral(" vertaald"), "nettoyage");

    QTemporaryDir tmp;
    // classeur écrit puis relu (une langue déjà commencée est reprise)
    const QString x = tmp.filePath(QStringLiteral("pixane-video-nl.xlsx"));
    verifier(classeur::ecrire(x, QStringLiteral("nl"), QStringLiteral("Pixane Video"), en,
                              {{avecRepere, QStringLiteral("%1 <ok> & \"zo\"\x01")}})
                 .isEmpty(),
             "écriture du classeur");
    classeur::Lu lu = classeur::lire(x);
    verifier(lu.erreur.isEmpty() && lu.code == QLatin1String("nl"), "code relu dans l'en-tête");
    verifier(lu.textes.size() == 1 && lu.textes.value(avecRepere) == QStringLiteral("%1 <ok> & \"zo\""),
             "traduction relue (caractère interdit retiré)");
    verifier(classeur::codeDeLEntete(QStringLiteral("Traduction / Translation (pt-BR — Português)")) == QLatin1String("pt-BR"),
             "code pt-BR");

    // classeur « réenregistré » : textes partagés, texte mis en forme et phonétique, colonne B sautée, texte en ligne
    const QByteArray tete = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    const QByteArray ns = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"";
    const QByteArray classeurXml = tete + "<workbook " + ns + " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                                   "<sheets><sheet name=\"Feuil1\" sheetId=\"1\" r:id=\"rId7\"/></sheets></workbook>";
    const QByteArray rels = tete + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                            "<Relationship Id=\"rId7\" Type=\"x\" Target=\"/xl/worksheets/feuille.xml\"/></Relationships>";
    const QByteArray partages = tete + "<sst " + ns + " count=\"3\"><si><t>en-tête</t></si>"
                                "<si><t>Traduction (de — Deutsch)</t></si>"
                                "<si><r><rPr><b/></rPr><t>Abbre</t></r><r><t xml:space=\"preserve\">chen</t></r>"
                                "<rPh><t>ignoré</t></rPh></si></sst>";
    const QString cle = QStringLiteral("Annuler");
    const QByteArray feuille = tete + "<worksheet " + ns + "><sheetData>"
                               "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"C1\" t=\"s\"><v>1</v></c></row>"
                               "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>" + cle.toUtf8() + "</t></is></c>"
                               "<c r=\"C2\" t=\"s\"><v>2</v></c></row>"
                               "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>vide</t></is></c></row>"
                               "</sheetData></worksheet>";
    const QString y = tmp.filePath(QStringLiteral("enregistre.xlsx"));
    zip(y, {{QStringLiteral("xl/workbook.xml"), classeurXml}, {QStringLiteral("xl/_rels/workbook.xml.rels"), rels},
            {QStringLiteral("xl/sharedStrings.xml"), partages}, {QStringLiteral("xl/worksheets/feuille.xml"), feuille}});
    lu = classeur::lire(y);
    verifier(lu.erreur.isEmpty() && lu.code == QLatin1String("de") && lu.textes.size() == 1
                 && lu.textes.value(cle) == QStringLiteral("Abbrechen"),
             "classeur réenregistré");

    // DTD refusée
    const QString z = tmp.filePath(QStringLiteral("dtd.xlsx"));
    zip(z, {{QStringLiteral("xl/workbook.xml"),
             tete + "<!DOCTYPE w [<!ENTITY a \"aaaa\">]><workbook " + ns + "><sheets/></workbook>"}});
    verifier(!classeur::lire(z).erreur.isEmpty(), "DTD refusée");
    verifier(!classeur::lire(tmp.filePath(QStringLiteral("absent.xlsx"))).erreur.isEmpty(), "fichier absent");

    // .json accepté, code pris dans le nom
    const QString j = tmp.filePath(QStringLiteral("pixane-video-de.json"));
    {
        QFile f(j);
        f.open(QIODevice::WriteOnly);
        f.write(QJsonDocument(QJsonObject{{cle, QStringLiteral("Abbrechen")}}).toJson());
    }
    lu = classeur::lire(j);
    verifier(lu.code == QLatin1String("de") && lu.textes.value(cle) == QStringLiteral("Abbrechen"), "fichier .json");

    // traduction en essai : listée avec sa part, installée, texte absent -> anglais
    QDir(langue::dossierEssais()).removeRecursively();
    QDir().mkpath(langue::dossierEssais());
    {
        QFile f(langue::fichierEssai(QStringLiteral("nl")));
        f.open(QIODevice::WriteOnly);
        f.write(QJsonDocument(QJsonObject{{cle, QStringLiteral("Annuleren")}}).toJson());
    }
    QFile(langue::dossierEssais() + QStringLiteral("/..%2Fx.json")).open(QIODevice::WriteOnly);
    bool vu = false;
    for (const auto &l : langue::disponibles())
        if (l.code == QLatin1String("nl"))
            vu = l.essai && l.pourcent == 0 && langue::libelle(l).contains(QStringLiteral("Nederlands — 0 %"));
    verifier(vu, "traduction en essai listée");
    verifier(langue::codes().size() == 3, "fichier au nom douteux ignoré");
    verifier(langue::installer(app, QStringLiteral("nl")) == QLatin1String("nl"), "langue installée");
    verifier(QCoreApplication::translate("x", "Annuler") == QStringLiteral("Annuleren"), "texte traduit");
    QString autre;
    for (auto it = en.begin(); it != en.end() && autre.isEmpty(); ++it)
        if (it.key() != cle && !it.key().contains(QLatin1Char('|')) && it.key() != it.value())
            autre = it.key();
    verifier(QCoreApplication::translate("x", autre.toUtf8().constData()) == en.value(autre), "texte absent en anglais");
    verifier(QCoreApplication::translate("x", "texte que personne ne connaît") == QStringLiteral("texte que personne ne connaît"),
             "texte inconnu en français");
    QDir(langue::dossierEssais()).removeRecursively();

    verifier(aidants::texteAPropos(QStringLiteral("Pixane Video")).contains(QStringLiteral("Translate")), "invitation (en anglais : langue nl installée plus haut)");

    std::printf("%d erreur(s)\n", g_erreurs);
    return g_erreurs ? 1 : 0;
}
