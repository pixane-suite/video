// pixane-mcp.exe : relais entre un assistant IA (Claude Code, Claude Desktop… : protocole MCP par l'entrée et la sortie
// standard) et Pixane Video ouvert (serveur sur 127.0.0.1, voir assistant.h). Chaque ligne reçue (une demande
// JSON-RPC) est envoyée à Pixane Video avec le jeton lu dans %LOCALAPPDATA%\Pixane\assistant\pixane-video.json ; la
// réponse est écrite sur une ligne. Rien d'autre n'est lu ni envoyé.
#include <cstdio>
#include <iostream>
#include <string>

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTcpSocket>

#include <fcntl.h>
#include <io.h>

namespace {

QString fichierConnexion()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/Pixane/assistant/pixane-video.json");
}

void ecrire(const QJsonObject &o)
{
    const QByteArray l = QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
    std::fwrite(l.constData(), 1, size_t(l.size()), stdout);
    std::fflush(stdout);
}

QJsonObject erreur(const QJsonValue &id, const QString &message)
{
    return QJsonObject{{"jsonrpc", "2.0"}, {"id", id}, {"error", QJsonObject{{"code", -32000}, {"message", message}}}};
}

// envoie une demande ; renvoie le corps de la réponse (vide : notification acceptée), ou « erreur » rempli
QByteArray envoyer(const QByteArray &demande, QString &probleme)
{
    QFile f(fichierConnexion());
    if (!f.open(QIODevice::ReadOnly)) {
        probleme = QStringLiteral("Pixane Video is not open, or the option \"Let an AI assistant control Pixane Video\" "
                                  "is not ticked (Preferences > AI). / Pixane Video n'est pas ouvert, ou la case « Laisser "
                                  "un assistant IA piloter Pixane Video » n'est pas cochée (Préférences > IA).");
        return {};
    }
    const QJsonObject c = QJsonDocument::fromJson(f.readAll()).object();
    const quint16 port = quint16(c.value("port").toInt());
    const QByteArray jeton = c.value("jeton").toString().toLatin1();
    static QTcpSocket s; // une seule connexion gardée ouverte
    static quint16 portOuvert = 0;
    if (s.state() != QAbstractSocket::ConnectedState || portOuvert != port) {
        s.abort();
        s.connectToHost(QStringLiteral("127.0.0.1"), port);
        if (!s.waitForConnected(3000)) {
            probleme = QStringLiteral("Pixane Video does not answer (closed?). / Pixane Video ne répond pas (fermé ?).");
            return {};
        }
        portOuvert = port;
    }
    QByteArray r = "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                   "Accept: application/json, text/event-stream\r\nAuthorization: Bearer "
                   + jeton + "\r\nContent-Length: " + QByteArray::number(demande.size()) + "\r\n\r\n" + demande;
    s.write(r);
    s.waitForBytesWritten(5000);
    QByteArray recu;
    // une action longue (calcul, puis choix de l'utilisateur dans une fenêtre) : jusqu'à 1 heure ; jamais renvoyée
    // (elle serait faite deux fois)
    for (int attente = 0; recu.indexOf("\r\n\r\n") < 0; ++attente) {
        if (!s.waitForReadyRead(1000)) {
            if (s.state() != QAbstractSocket::ConnectedState || attente > 3600) {
                probleme = attente > 3600 ? QStringLiteral("Pixane Video is still busy with this action (over 1 hour). Do not "
                                                           "send it again: call read_timeline in a while. / Pixane Video "
                                                           "travaille encore sur cette action.")
                                          : QStringLiteral("Pixane Video stopped answering. / Pixane Video ne répond plus.");
                s.abort();
                return {};
            }
            continue;
        }
        recu += s.readAll();
    }
    const int fin = recu.indexOf("\r\n\r\n");
    const QByteArray entetes = recu.left(fin);
    const int code = entetes.mid(9, 3).toInt();
    qint64 longueur = 0;
    for (const QByteArray &l : entetes.split('\n'))
        if (l.toLower().startsWith("content-length:"))
            longueur = l.mid(15).trimmed().toLongLong();
    QByteArray corps = recu.mid(fin + 4);
    while (corps.size() < longueur && s.waitForReadyRead(30000))
        corps += s.readAll();
    if (code == 401)
        probleme = QStringLiteral("Pixane Video refused the connection (key changed: restart the assistant). / Pixane Video a "
                                  "refusé la connexion (clé changée : relancez l'assistant).");
    else if (code != 200 && code != 202)
        probleme = QStringLiteral("Pixane Video answered with error %1.").arg(code);
    return corps;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    std::string ligne;
    while (std::getline(std::cin, ligne)) {
        QByteArray demande = QByteArray::fromStdString(ligne).trimmed();
        if (demande.isEmpty())
            continue;
        const QJsonObject o = QJsonDocument::fromJson(demande).object();
        const bool notification = !o.contains("id");
        QString probleme;
        const QByteArray reponse = envoyer(demande, probleme);
        if (notification)
            continue;
        if (!probleme.isEmpty() && reponse.isEmpty()) {
            ecrire(erreur(o.value("id"), probleme));
            continue;
        }
        if (!reponse.isEmpty()) {
            const QByteArray l = QJsonDocument::fromJson(reponse).toJson(QJsonDocument::Compact) + '\n';
            std::fwrite(l.constData(), 1, size_t(l.size()), stdout);
            std::fflush(stdout);
        }
    }
    return 0;
}
