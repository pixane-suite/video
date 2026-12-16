#include "classeur_traduction.h"

#include "langue.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>
#include <QXmlStreamReader>
#include <QtCore/private/qzipreader_p.h>
#include <QtCore/private/qzipwriter_p.h>

#include <algorithm>

namespace classeur {

namespace {

QString tr(const char *texte)
{
    return QCoreApplication::translate("classeur", texte);
}

constexpr qint64 TAILLE_MAX = 64LL * 1024 * 1024; // par partie du classeur, et pour un fichier .json

const char *const NS_MAIN = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
const char *const NS_REL = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";

// Texte pour le XML : caractères spéciaux échappés, caractères interdits retirés.
QString echapper(const QString &t)
{
    QString r;
    r.reserve(t.size());
    for (const QChar c : t) {
        const char16_t u = c.unicode();
        if (u < 0x20 && u != '\t' && u != '\n' && u != '\r')
            continue;
        if (u == 0xFFFE || u == 0xFFFF)
            continue;
        switch (u) {
        case '&': r += QStringLiteral("&amp;"); break;
        case '<': r += QStringLiteral("&lt;"); break;
        case '>': r += QStringLiteral("&gt;"); break;
        case '"': r += QStringLiteral("&quot;"); break;
        default: r += c;
        }
    }
    return r;
}

// Une partie du classeur, analysée ; null si absente. Refuse les DTD (entités) et les parties trop grosses.
struct Partie
{
    QByteArray donnees;
    bool presente = false;
};

Partie partie(QZipReader &zip, const QString &nom, QString &erreur)
{
    Partie p;
    for (const QZipReader::FileInfo &f : zip.fileInfoList())
        if (f.filePath == nom) {
            if (f.size > TAILLE_MAX) {
                erreur = tr("Ce fichier de traduction est trop gros.");
                return p;
            }
            p.donnees = zip.fileData(nom);
            p.presente = true;
            if (p.donnees.size() > TAILLE_MAX) {
                erreur = tr("Ce fichier de traduction est trop gros.");
                p.presente = false;
            }
            return p;
        }
    return p;
}

// Lecteur XML qui refuse toute DTD.
bool suivant(QXmlStreamReader &x, QString &erreur)
{
    x.readNext();
    if (x.tokenType() == QXmlStreamReader::DTD) {
        erreur = tr("Ce fichier n'est pas un classeur Excel (.xlsx).");
        return false;
    }
    if (x.hasError()) {
        erreur = tr("Ce fichier n'est pas un classeur Excel (.xlsx).");
        return false;
    }
    return !x.atEnd();
}

// Texte d'un élément <si> ou <is> : toutes ses parties <t> (texte mis en forme compris), sans les indications
// phonétiques (<rPh>). Le lecteur est sur l'élément de départ ; il s'arrête sur sa fin.
QString texteDe(QXmlStreamReader &x, QString &erreur)
{
    const QString fin = x.name().toString();
    QString r;
    int phonetique = 0;
    while (suivant(x, erreur)) {
        if (x.isStartElement()) {
            if (x.name() == QLatin1String("rPh"))
                ++phonetique;
            else if (x.name() == QLatin1String("t") && phonetique == 0)
                r += x.readElementText(QXmlStreamReader::IncludeChildElements);
        } else if (x.isEndElement()) {
            if (x.name() == QLatin1String("rPh"))
                --phonetique;
            else if (x.name() == fin)
                break;
        }
    }
    return r.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
}

// « C12 » -> 2 (colonnes comptées depuis 0) ; sans référence, la suivante.
int colonne(const QString &ref, int suivante)
{
    int col = 0, i = 0;
    for (; i < ref.size() && ref.at(i).isLetter() && ref.at(i).unicode() < 128; ++i)
        col = col * 26 + (ref.at(i).toUpper().unicode() - 'A' + 1);
    return i == 0 ? suivante : col - 1;
}

QString codeDuNom(const QString &chemin)
{
    static const QRegularExpression re(QStringLiteral("(?:^|[-_ .])([a-z]{2,3}(?:-[A-Z]{2})?)$"));
    const auto m = re.match(QFileInfo(chemin).completeBaseName());
    return m.hasMatch() && langue::codeValable(m.captured(1)) ? m.captured(1) : QString();
}

QList<QStringList> lignes(const QString &chemin, QString &erreur)
{
    QList<QStringList> r;
    QZipReader zip(chemin);
    if (!zip.isReadable() || zip.status() != QZipReader::NoError) {
        erreur = tr("Ce fichier n'est pas un classeur Excel (.xlsx).");
        return r;
    }
    const Partie classeurXml = partie(zip, QStringLiteral("xl/workbook.xml"), erreur);
    if (!erreur.isEmpty())
        return r;
    if (!classeurXml.presente) {
        erreur = tr("Ce fichier n'est pas un classeur Excel (.xlsx).");
        return r;
    }
    // première feuille -> son identifiant -> son fichier
    QString id;
    {
        QXmlStreamReader x(classeurXml.donnees);
        while (id.isEmpty() && suivant(x, erreur))
            if (x.isStartElement() && x.name() == QLatin1String("sheet"))
                id = x.attributes().value(QLatin1String(NS_REL), QLatin1String("id")).toString();
        if (!erreur.isEmpty())
            return r;
    }
    if (id.isEmpty()) {
        erreur = tr("Ce classeur n'a aucune feuille.");
        return r;
    }
    QString cible = QStringLiteral("worksheets/sheet1.xml");
    {
        const Partie rels = partie(zip, QStringLiteral("xl/_rels/workbook.xml.rels"), erreur);
        if (!erreur.isEmpty())
            return r;
        QXmlStreamReader x(rels.donnees);
        while (rels.presente && suivant(x, erreur))
            if (x.isStartElement() && x.name() == QLatin1String("Relationship")
                && x.attributes().value(QLatin1String("Id")) == id) {
                cible = x.attributes().value(QLatin1String("Target")).toString();
                break;
            }
        if (!erreur.isEmpty())
            return r;
    }
    const QString cheminFeuille = cible.startsWith(QLatin1Char('/')) ? cible.mid(1) : QStringLiteral("xl/") + cible;
    const Partie feuille = partie(zip, cheminFeuille, erreur);
    if (!erreur.isEmpty())
        return r;
    if (!feuille.presente) {
        erreur = tr("Ce classeur n'a aucune feuille.");
        return r;
    }
    // textes partagés
    QStringList partages;
    {
        const Partie s = partie(zip, QStringLiteral("xl/sharedStrings.xml"), erreur);
        if (!erreur.isEmpty())
            return r;
        QXmlStreamReader x(s.donnees);
        while (s.presente && suivant(x, erreur))
            if (x.isStartElement() && x.name() == QLatin1String("si"))
                partages << texteDe(x, erreur);
        if (!erreur.isEmpty())
            return r;
    }
    // lignes de la feuille
    QXmlStreamReader x(feuille.donnees);
    QStringList ligne;
    bool dansLigne = false;
    while (suivant(x, erreur)) {
        if (x.isStartElement() && x.name() == QLatin1String("row")) {
            ligne.clear();
            dansLigne = true;
        } else if (x.isEndElement() && x.name() == QLatin1String("row")) {
            r << ligne;
            dansLigne = false;
        } else if (dansLigne && x.isStartElement() && x.name() == QLatin1String("c")) {
            const int col = colonne(x.attributes().value(QLatin1String("r")).toString(), int(ligne.size()));
            const QString type = x.attributes().value(QLatin1String("t")).toString();
            QString valeur;
            while (suivant(x, erreur)) {
                if (x.isEndElement() && x.name() == QLatin1String("c"))
                    break;
                if (!x.isStartElement())
                    continue;
                if (x.name() == QLatin1String("is")) {
                    valeur = texteDe(x, erreur);
                } else if (x.name() == QLatin1String("v")) {
                    const QString v = x.readElementText();
                    if (type == QLatin1String("s")) {
                        bool ok = false;
                        const int i = v.toInt(&ok);
                        valeur = ok && i >= 0 && i < partages.size() ? partages.at(i) : QString();
                    } else if (type != QLatin1String("inlineStr")) {
                        valeur = v;
                    }
                }
            }
            if (col < 0 || col > 16384)
                continue;
            while (ligne.size() < col)
                ligne << QString();
            if (ligne.size() == col)
                ligne << valeur;
            else
                ligne[col] = valeur;
        }
    }
    return r;
}

} // namespace

QString entete(const QString &code)
{
    return QStringLiteral("Traduction / Translation (%1 — %2)").arg(code, langue::nom(code));
}

QString nomPropose(const QString &logiciel, const QString &code)
{
    return logiciel.toLower().replace(QLatin1Char(' '), QLatin1Char('-')) + QLatin1Char('-') + code + QStringLiteral(".xlsx");
}

QString codeDeLEntete(const QString &texte)
{
    static const QRegularExpression re(QStringLiteral("\\(([a-z]{2,3}(?:-[A-Z]{2})?)\\b"));
    const auto m = re.match(texte);
    return m.hasMatch() && langue::codeValable(m.captured(1)) ? m.captured(1) : QString();
}

QString ecrire(const QString &chemin, const QString &code, const QString &nomFeuille,
               const QHash<QString, QString> &anglais, const QHash<QString, QString> &existant)
{
    QStringList cles = anglais.keys();
    std::sort(cles.begin(), cles.end());
    QList<QStringList> rangs;
    rangs << QStringList{QStringLiteral("Français (texte d'origine)"), QStringLiteral("English (reference)"), entete(code)};
    for (const QString &fr : cles)
        rangs << QStringList{fr, anglais.value(fr), existant.value(fr)};

    QString feuille;
    feuille += QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                              "<worksheet xmlns=\"%1\">").arg(QLatin1String(NS_MAIN));
    // première ligne figée, pour garder les titres en vue
    feuille += QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" "
                              "activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews>"
                              "<cols><col min=\"1\" max=\"1\" width=\"60\" customWidth=\"1\"/><col min=\"2\" max=\"2\" "
                              "width=\"60\" customWidth=\"1\"/><col min=\"3\" max=\"3\" width=\"70\" customWidth=\"1\"/></cols>"
                              "<sheetData>");
    for (int r = 0; r < rangs.size(); ++r) {
        feuille += QStringLiteral("<row r=\"%1\">").arg(r + 1);
        for (int c = 0; c < 3; ++c) {
            const int style = r == 0 ? 1 : c == 2 ? 2 : 0;
            feuille += QStringLiteral("<c r=\"%1%2\" s=\"%3\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%4</t></is></c>")
                           .arg(QChar(u'A' + c)).arg(r + 1).arg(style).arg(echapper(rangs[r][c]));
        }
        feuille += QStringLiteral("</row>");
    }
    feuille += QStringLiteral("</sheetData></worksheet>");

    QZipWriter zip(chemin);
    if (zip.status() != QZipWriter::NoError)
        return tr("Impossible d'écrire ce fichier.");
    zip.setCompressionPolicy(QZipWriter::AlwaysCompress);
    const QString entete = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
    zip.addFile(QStringLiteral("[Content_Types].xml"), (entete + QStringLiteral(
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
        "</Types>")).toUtf8());
    zip.addFile(QStringLiteral("_rels/.rels"), (entete + QStringLiteral(
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>")).toUtf8());
    zip.addFile(QStringLiteral("xl/workbook.xml"), (entete + QStringLiteral(
        "<workbook xmlns=\"%1\" xmlns:r=\"%2\"><sheets><sheet name=\"%3\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>")
        .arg(QLatin1String(NS_MAIN), QLatin1String(NS_REL), echapper(nomFeuille.left(31)))).toUtf8());
    zip.addFile(QStringLiteral("xl/_rels/workbook.xml.rels"), (entete + QStringLiteral(
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "</Relationships>")).toUtf8());
    // styles : 0 normal (retour à la ligne), 1 en-tête gras sur fond gris, 2 colonne à remplir sur fond jaune pâle
    zip.addFile(QStringLiteral("xl/styles.xml"), (entete + QStringLiteral(
        "<styleSheet xmlns=\"%1\">"
        "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"4\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFE7E6E6\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFFF8DC\"/></patternFill></fill></fills>"
        "<borders count=\"1\"><border/></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"3\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"3\" borderId=\"0\" xfId=\"0\" applyFill=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "</cellXfs><cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
        "</styleSheet>").arg(QLatin1String(NS_MAIN))).toUtf8());
    zip.addFile(QStringLiteral("xl/worksheets/sheet1.xml"), feuille.toUtf8());
    zip.close();
    return zip.status() == QZipWriter::NoError ? QString() : tr("Impossible d'écrire ce fichier.");
}

Lu lire(const QString &chemin)
{
    Lu r;
    if (chemin.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
        QFile f(chemin);
        if (!f.open(QIODevice::ReadOnly) || f.size() > TAILLE_MAX) {
            r.erreur = tr("Ce fichier de traduction est trop gros.");
            return r;
        }
        QJsonParseError e;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &e);
        if (e.error != QJsonParseError::NoError || !doc.isObject()) {
            r.erreur = e.errorString();
            return r;
        }
        const QJsonObject o = doc.object();
        for (auto it = o.begin(); it != o.end(); ++it)
            if (it.value().isString())
                r.textes.insert(it.key(), it.value().toString());
        r.code = codeDuNom(chemin);
        return r;
    }
    const QList<QStringList> rangs = lignes(chemin, r.erreur);
    if (!r.erreur.isEmpty())
        return r;
    if (!rangs.isEmpty() && rangs.first().size() > 2)
        r.code = codeDeLEntete(rangs.first().at(2));
    for (int i = 1; i < rangs.size(); ++i) {
        const QStringList &l = rangs.at(i);
        if (l.size() > 2 && !l.at(0).isEmpty() && !l.at(2).isEmpty())
            r.textes.insert(l.at(0), l.at(2));
    }
    if (r.code.isEmpty())
        r.code = codeDuNom(chemin);
    return r;
}

} // namespace classeur
