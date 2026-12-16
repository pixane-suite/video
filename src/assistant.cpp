#include "assistant.h"

#include "journal_bord.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QPointer>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>

namespace assistant {

namespace {
QString tr(const char *texte) { return QCoreApplication::translate("Assistant", texte); }

constexpr quint16 PORT_DEPART = 47821; // puis les 9 suivants s'il est pris
constexpr qint64 TAILLE_MAX = 4 << 20; // demande refusée au-delà (4 Mo)
const char *const VERSIONS[] = {"2025-06-18", "2025-03-26", "2024-11-05"}; // la première : la plus récente

QJsonObject erreurRpc(const QJsonValue &id, int code, const QString &message)
{
    return QJsonObject{{"jsonrpc", "2.0"}, {"id", id}, {"error", QJsonObject{{"code", code}, {"message", message}}}};
}
} // namespace

bool actif() { return QSettings().value("ia/assistant", false).toBool(); }
void setActif(bool a) { QSettings().setValue("ia/assistant", a); }

QString fichierConnexion()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/assistant/")
           + QLatin1String(NOM_SERVEUR) + QStringLiteral(".json");
}

QString relais() { return QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-mcp.exe")); }

QString texteInstallation()
{
    const QString exe = relais();
    QString json = exe;
    json.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    return tr("Pilotage de Pixane Video par un assistant IA (protocole MCP). Pixane Video doit être ouvert, avec la case "
              "« Laisser un assistant IA piloter Pixane Video » cochée (Préférences > IA).")
           + QStringLiteral("\n\n") + tr("Claude Code : dans un terminal, tapez")
           + QStringLiteral("\n  claude mcp add %1 -- \"%2\"\n\n").arg(QLatin1String(NOM_SERVEUR), exe)
           + tr("Claude Desktop : Paramètres > Développeur > Modifier la configuration, puis ajoutez dans "
                "claude_desktop_config.json :")
           + QStringLiteral("\n{\n  \"mcpServers\": {\n    \"%1\": { \"command\": \"%2\" }\n  }\n}\n\n")
                 .arg(QLatin1String(NOM_SERVEUR), json)
           + tr("Autre assistant compatible MCP : un serveur « stdio » dont la commande est le fichier ci-dessus, sans "
                "argument.");
}

Serveur::Serveur(QObject *parent) : QObject(parent) {}

Serveur::~Serveur() { arreter(); }

bool Serveur::enMarche() const { return m_serveur && m_serveur->isListening(); }

bool Serveur::demarrer()
{
    if (enMarche())
        return true;
    m_serveur = new QTcpServer(this);
    for (quint16 p = PORT_DEPART; p < PORT_DEPART + 10; ++p)
        if (m_serveur->listen(QHostAddress::LocalHost, p)) {
            m_port = p;
            break;
        }
    if (!m_serveur->isListening()) {
        jb::ecrire(jb::Partie::Assistant, jb::Niveau::Erreur, "assistant : aucun port libre de %d à %d", PORT_DEPART, PORT_DEPART + 9);
        delete m_serveur;
        m_serveur = nullptr;
        return false;
    }
    QByteArray octets(24, Qt::Uninitialized);
    QRandomGenerator::system()->fillRange(reinterpret_cast<quint32 *>(octets.data()), octets.size() / 4);
    m_jeton = QString::fromLatin1(octets.toHex());
    connect(m_serveur, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *s = m_serveur->nextPendingConnection()) {
            connect(s, &QTcpSocket::readyRead, this, [this, s] { lire(s); });
            connect(s, &QTcpSocket::disconnected, this, [this, s] {
                m_tampons.remove(s);
                s->deleteLater();
            });
        }
    });
    // fichier lu par pixane-mcp.exe : seulement dans le profil de l'utilisateur
    QDir().mkpath(QFileInfo(fichierConnexion()).absolutePath());
    QSaveFile f(fichierConnexion());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"port", m_port},
                                          {"jeton", m_jeton},
                                          {"pid", qint64(QCoreApplication::applicationPid())},
                                          {"logiciel", "Pixane Video"}})
                    .toJson());
        f.commit();
    }
    jb::ecrire(jb::Partie::Assistant, jb::Niveau::Info, "assistant : serveur en marche sur 127.0.0.1:%d", m_port);
    return true;
}

void Serveur::arreter()
{
    if (!m_serveur)
        return;
    m_serveur->close();
    for (QTcpSocket *s : m_tampons.keys())
        s->abort();
    m_tampons.clear();
    delete m_serveur;
    m_serveur = nullptr;
    QFile::remove(fichierConnexion());
    jb::ecrire(jb::Partie::Assistant, jb::Niveau::Info, "assistant : serveur arrêté");
}

void Serveur::repondre(QTcpSocket *s, int code, const QByteArray &corps, const QByteArray &type)
{
    const char *texte = code == 200 ? "OK" : code == 202 ? "Accepted" : code == 401 ? "Unauthorized"
                      : code == 403 ? "Forbidden" : code == 405 ? "Method Not Allowed" : code == 413 ? "Payload Too Large"
                                                                                       : "Bad Request";
    QByteArray r = "HTTP/1.1 " + QByteArray::number(code) + ' ' + texte + "\r\n";
    if (!corps.isEmpty())
        r += "Content-Type: " + type + "\r\n";
    r += "Content-Length: " + QByteArray::number(corps.size()) + "\r\nConnection: keep-alive\r\n\r\n" + corps;
    s->write(r);
}

void Serveur::lire(QTcpSocket *s)
{
    m_tampons[s] += s->readAll();
    if (m_occupe) { // une demande est en cours (image attendue…) : celle-ci passera juste après
        m_attente.insert(s);
        return;
    }
    m_occupe = true;
    traiterTampon(s);
    m_occupe = false;
    const QSet<QTcpSocket *> attente = std::exchange(m_attente, {});
    for (QTcpSocket *a : attente)
        QMetaObject::invokeMethod(this, [this, a] {
            if (m_tampons.contains(a))
                lire(a);
        }, Qt::QueuedConnection);
}

void Serveur::traiterTampon(QTcpSocket *socket)
{
    const QPointer<QTcpSocket> s(socket);
    for (;;) {
        if (!s || !m_tampons.contains(s))
            return;
        QByteArray t = m_tampons.value(s);
        const int fin = t.indexOf("\r\n\r\n");
        if (fin < 0) {
            if (t.size() > 65536)
                s->abort();
            return;
        }
        const QList<QByteArray> lignes = t.left(fin).split('\n');
        const QList<QByteArray> premiere = lignes.value(0).trimmed().split(' ');
        QHash<QByteArray, QByteArray> entetes;
        for (int i = 1; i < lignes.size(); ++i) {
            const int deux = lignes[i].indexOf(':');
            if (deux > 0)
                entetes.insert(lignes[i].left(deux).trimmed().toLower(), lignes[i].mid(deux + 1).trimmed());
        }
        const qint64 longueur = entetes.value("content-length", "0").toLongLong();
        if (longueur < 0 || longueur > TAILLE_MAX) {
            repondre(s, 413, {});
            s->disconnectFromHost();
            return;
        }
        if (t.size() < fin + 4 + longueur)
            return; // le corps n'est pas encore arrivé
        const QByteArray corps = t.mid(fin + 4, longueur);
        m_tampons[s] = t.mid(fin + 4 + longueur);

        const QByteArray methode = premiere.value(0), chemin = premiere.value(1);
        // une page web ouverte dans un navigateur ne doit pas pouvoir piloter le montage
        const QByteArray origine = entetes.value("origin");
        static const QRegularExpression locale(QStringLiteral("^https?://(127\\.0\\.0\\.1|localhost)(:\\d+)?$"));
        if (!origine.isEmpty() && !locale.match(QString::fromLatin1(origine)).hasMatch()) {
            repondre(s, 403, {});
            continue;
        }
        if (entetes.value("authorization") != "Bearer " + m_jeton.toLatin1()) {
            jb::ecrire(jb::Partie::Assistant, jb::Niveau::Attention, "assistant : demande refusée (jeton absent ou faux)");
            repondre(s, 401, {});
            continue;
        }
        if (methode != "POST" || (chemin != "/mcp" && chemin != "/")) {
            repondre(s, 405, {});
            continue;
        }
        QJsonParseError e;
        const QJsonDocument doc = QJsonDocument::fromJson(corps, &e);
        if (e.error != QJsonParseError::NoError) {
            repondre(s, 400, QJsonDocument(erreurRpc(QJsonValue::Null, -32700, QStringLiteral("Parse error"))).toJson(QJsonDocument::Compact));
            continue;
        }
        if (doc.isArray()) { // lot de demandes (anciennes versions du protocole)
            QJsonArray reponses;
            for (const QJsonValue &v : doc.array())
                if (const QJsonObject r = traiter(v.toObject()); !r.isEmpty())
                    reponses << r;
            if (!s)
                return;
            if (reponses.isEmpty())
                repondre(s, 202, {});
            else
                repondre(s, 200, QJsonDocument(reponses).toJson(QJsonDocument::Compact));
            continue;
        }
        const QJsonObject r = traiter(doc.object());
        if (!s)
            return;
        if (r.isEmpty())
            repondre(s, 202, {});
        else
            repondre(s, 200, QJsonDocument(r).toJson(QJsonDocument::Compact));
    }
}

QJsonObject Serveur::traiter(const QJsonObject &d)
{
    const QString methode = d.value("method").toString();
    const QJsonValue id = d.value("id");
    if (!d.contains("id") || id.isNull())
        return {}; // notification (notifications/initialized, annulation…) : pas de réponse
    const auto resultat = [&](const QJsonObject &r) { return QJsonObject{{"jsonrpc", "2.0"}, {"id", id}, {"result", r}}; };

    if (methode == QLatin1String("initialize")) {
        const QJsonObject p = d.value("params").toObject();
        const QString voulue = p.value("protocolVersion").toString();
        QString version = QString::fromLatin1(VERSIONS[0]);
        for (const char *v : VERSIONS)
            if (voulue == QLatin1String(v))
                version = voulue;
        m_client = p.value("clientInfo").toObject().value("name").toString();
        jb::ecrire(jb::Partie::Assistant, jb::Niveau::Info, "assistant : connexion de « %s » (protocole %s)", qUtf8Printable(m_client), qUtf8Printable(version));
        emit connecte(m_client);
        return resultat(QJsonObject{
            {"protocolVersion", version},
            {"capabilities", QJsonObject{{"tools", QJsonObject{{"listChanged", false}}}}},
            {"serverInfo", QJsonObject{{"name", NOM_SERVEUR},
                                       {"title", "Pixane Video"},
                                       {"version", QCoreApplication::applicationVersion()}}},
            {"instructions", instructions}});
    }
    if (methode == QLatin1String("ping"))
        return resultat({});
    if (methode == QLatin1String("tools/list")) {
        QJsonArray l;
        for (const Outil &o : outils) {
            QJsonObject schema = o.schema;
            if (!schema.contains("type"))
                schema.insert("type", "object");
            if (!schema.contains("properties"))
                schema.insert("properties", QJsonObject{});
            QJsonObject outil{{"name", o.nom}, {"description", o.description}, {"inputSchema", schema}};
            if (!o.modifie)
                outil.insert("annotations", QJsonObject{{"readOnlyHint", true}});
            l << outil;
        }
        return resultat(QJsonObject{{"tools", l}});
    }
    if (methode == QLatin1String("tools/call")) {
        const QJsonObject p = d.value("params").toObject();
        const QString nom = p.value("name").toString();
        bool connu = false;
        for (const Outil &o : outils)
            connu = connu || o.nom == nom;
        if (!connu || !executer)
            return erreurRpc(id, -32602, QStringLiteral("Unknown tool: %1").arg(nom));
        jb::ecrire(jb::Partie::Assistant, jb::Niveau::Info, "assistant : outil %s %s", qUtf8Printable(nom),
                QJsonDocument(p.value("arguments").toObject()).toJson(QJsonDocument::Compact).left(600).constData());
        const Reponse r = executer(nom, p.value("arguments").toObject());
        QJsonArray contenu{QJsonObject{{"type", "text"}, {"text", r.texte}}};
        if (!r.png.isEmpty())
            contenu << QJsonObject{{"type", "image"}, {"data", QString::fromLatin1(r.png.toBase64())}, {"mimeType", "image/png"}};
        if (r.erreur)
            jb::ecrire(jb::Partie::Assistant, jb::Niveau::Attention, "assistant : %s : %s", qUtf8Printable(nom), qUtf8Printable(r.texte.left(300)));
        return resultat(QJsonObject{{"content", contenu}, {"isError", r.erreur}});
    }
    return erreurRpc(id, -32601, QStringLiteral("Method not found: %1").arg(methode));
}

} // namespace assistant
