// pixane-mcp.exe : relais entre un assistant IA (Claude Code, Claude Desktop… : protocole MCP par l'entrée et la sortie
// standard) et Pixane Video ouvert (serveur sur 127.0.0.1, voir assistant.h). Chaque ligne reçue (une demande
// JSON-RPC) est envoyée à Pixane Video avec le jeton lu dans %LOCALAPPDATA%\Pixane\assistant\pixane-video.json ; la
// réponse est écrite sur une ligne. Rien d'autre n'est lu ni envoyé.
// Une demande qui arrive pendant qu'une autre travaille part tout de suite par une autre connexion (un ouvrier par
// connexion) : Pixane Video répond alors « occupé » au lieu de la laisser attendre derrière (21/12/2026).
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QThread>

#include <fcntl.h>
#include <io.h>

namespace {

QString fichierConnexion()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/Pixane/assistant/pixane-video.json");
}

std::mutex g_sortie; // une ligne par réponse, même quand plusieurs arrivent en même temps

void ecrireLigne(const QByteArray &l)
{
    std::lock_guard<std::mutex> v(g_sortie);
    std::fwrite(l.constData(), 1, size_t(l.size()), stdout);
    std::fflush(stdout);
}

void ecrire(const QJsonObject &o)
{
    ecrireLigne(QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n');
}

QJsonObject erreur(const QJsonValue &id, const QString &message)
{
    return QJsonObject{{"jsonrpc", "2.0"}, {"id", id}, {"error", QJsonObject{{"code", -32000}, {"message", message}}}};
}

// envoie une demande ; renvoie le corps de la réponse (vide : notification acceptée), ou « erreur » rempli
QByteArray envoyer(QTcpSocket &s, quint16 &portOuvert, const QByteArray &demande, QString &probleme)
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

void traiter(QTcpSocket &s, quint16 &port, const QByteArray &demande)
{
    const QJsonObject o = QJsonDocument::fromJson(demande).object();
    const bool notification = !o.contains("id");
    QString probleme;
    const QByteArray reponse = envoyer(s, port, demande, probleme);
    if (notification)
        return;
    if (!probleme.isEmpty() && reponse.isEmpty()) {
        ecrire(erreur(o.value("id"), probleme));
        return;
    }
    if (!reponse.isEmpty())
        ecrireLigne(QJsonDocument::fromJson(reponse).toJson(QJsonDocument::Compact) + '\n');
}

// Un ouvrier : un fil et sa connexion (gardée ouverte), qui traite les demandes qu'on lui donne, une à la fois.
struct Ouvrier {
    std::mutex m;
    std::condition_variable cv;
    std::deque<QByteArray> file;
    bool libre = true;
    QThread *fil = nullptr; // un fil de Qt : la connexion n'y marche pas dans un fil lancé autrement
    void travailler()
    {
        QTcpSocket s; // créée dans ce fil : elle y travaille
        quint16 port = 0;
        while (true) {
            QByteArray d;
            {
                std::unique_lock<std::mutex> v(m);
                cv.wait(v, [this] { return !file.empty(); });
                d = file.front();
                file.pop_front();
            }
            traiter(s, port, d);
            std::lock_guard<std::mutex> v(m);
            libre = file.empty();
        }
    }
};

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    std::vector<std::unique_ptr<Ouvrier>> ouvriers;
    std::string ligne;
    while (std::getline(std::cin, ligne)) {
        QByteArray demande = QByteArray::fromStdString(ligne).trimmed();
        if (demande.isEmpty())
            continue;
        Ouvrier *o = nullptr; // le premier libre (sa connexion est déjà ouverte), sinon un nouveau
        for (auto &x : ouvriers) {
            std::lock_guard<std::mutex> v(x->m);
            if (x->libre) {
                x->libre = false;
                x->file.push_back(demande);
                o = x.get();
                break;
            }
        }
        if (!o) {
            ouvriers.push_back(std::make_unique<Ouvrier>());
            o = ouvriers.back().get();
            o->libre = false;
            o->file.push_back(demande);
            o->fil = QThread::create([o] { o->travailler(); });
            o->fil->start();
            continue;
        }
        o->cv.notify_one();
    }
    // entrée fermée (l'assistant s'en va) : fin, sans attendre les réponses (personne pour les lire)
    std::fflush(stdout);
    std::_Exit(0);
}
