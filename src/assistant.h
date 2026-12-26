// Pilotage de Pixane Video par un assistant IA (Claude Code, Claude Desktop, ou tout logiciel qui parle le protocole
// MCP). Décoché par défaut (Préférences > IA). Le serveur n'écoute que sur cet ordinateur (127.0.0.1) et demande un
// jeton tiré au hasard, rangé dans %LOCALAPPDATA%\Pixane\assistant\pixane-video.json (lu par pixane-mcp.exe, le
// petit relais que l'assistant lance). Rien n'est envoyé sur Internet par Pixane Video.
#pragma once

#include <functional>

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>

class QTcpServer;
class QTcpSocket;

namespace assistant {

bool actif();                    // case des Préférences
void setActif(bool actif);
QString fichierConnexion();      // port et jeton du serveur en marche
QString relais();                // chemin de pixane-mcp.exe (à côté de Pixane Video)
QString texteInstallation();     // à coller dans Claude Code ou Claude Desktop
constexpr const char *NOM_SERVEUR = "pixane-video";

// Branchement en un clic (Préférences > IA). Claude Code : « claude mcp add -s user » (tous les dossiers), l'ancien
// branchement du même nom remplacé. Claude Desktop : ajout dans claude_desktop_config.json (le reste gardé, copie
// .avant-pixane). Codex : table [mcp_servers.pixane-video] dans .codex\config.toml. Gemini CLI : .gemini\settings.json.
// LM Studio : .lmstudio\mcp.json. Essais : PIXANE_ESSAI_CLAUDE=<faux claude>, PIXANE_ESSAI_CLAUDE_DESKTOP=<faux dossier>,
// PIXANE_ESSAI_MAISON=<faux dossier de l'utilisateur> (Codex, Gemini CLI, LM Studio).
struct Branchement {
    bool ok = false;
    QString message;
};
QString trouverClaudeCode();          // vide : pas installé
QString dossierClaudeCode();          // où Claude Code s'ouvre (Préférences) ; au départ : le dossier des projets
void setDossierClaudeCode(const QString &d);
QStringList dossiersClaudeDesktop();  // vide : pas installé
Branchement brancherClaudeCode();     // attend la fin de « claude » (quelques secondes)
Branchement brancherClaudeDesktop();
QString dossierCodex();               // dossier de réglages ; vide : pas installé (les deux suivants aussi)
QString dossierGemini();
QString dossierLmStudio();
Branchement brancherCodex();
Branchement brancherGemini();
Branchement brancherLmStudio();
QString blocCodex();                  // texte à mettre dans config.toml
bool inscrireToml(QString &texte);    // ajoute ou remplace ce texte ; faux : écrit autrement, rien de changé
QString nomClient(const QString &client); // « claude-code » -> « Claude Code »…
// ouvre Claude Code dans un terminal (Windows Terminal, sinon une console), déjà branché par --mcp-config (fichier
// claude-code-mcp.json à côté du fichier de connexion) : rien à inscrire ni à redémarrer
Branchement ouvrirClaudeCode(const QString &dossierTravail, qint64 *pid = nullptr);
// installateur (case « Brancher aux assistants IA ») : /brancher-assistants coche la case et branche ceux qui sont là
int brancherInstallation();

// Réponse d'un outil : texte (et image PNG facultative) ; erreur : l'assistant voit que l'action n'a pas été faite.
struct Reponse {
    QString texte;
    bool erreur = false;
    QByteArray png; // image à montrer à l'assistant (vide : aucune)
    static Reponse ok(const QString &t) { return {t, false, {}}; }
    static Reponse echec(const QString &t) { return {t, true, {}}; }
};

struct Outil {
    QString nom, description;
    QJsonObject schema; // JSON Schema des arguments
    bool modifie = false; // change le montage (point de restauration, liste des changements)
};

// Serveur MCP (transport HTTP « streamable », réponses JSON simples) sur 127.0.0.1.
class Serveur : public QObject
{
    Q_OBJECT
public:
    explicit Serveur(QObject *parent = nullptr);
    ~Serveur() override;

    // outils, et la fonction qui les exécute (dans le fil de l'interface)
    QVector<Outil> outils;
    std::function<Reponse(const QString &nom, const QJsonObject &args)> executer;
    QString instructions; // conseils donnés à l'assistant à la connexion

    bool demarrer();      // faux si aucun port libre
    void arreter();
    bool enMarche() const;
    quint16 port() const { return m_port; }
    QString jeton() const { return m_jeton; }
    QString client() const { return m_client; } // nom donné par l'assistant connecté (« claude-code »…)
    // assistants présents : relais pixane-mcp dont la connexion (gardée ouverte tant qu'il vit) a donné le bon jeton
    int presents() const { return int(m_presents.size()); }

    // traite une demande JSON-RPC (vide : notification, pas de réponse) ; public pour les essais
    QJsonObject traiter(const QJsonObject &demande);

signals:
    void connecte(const QString &client);
    void presence(int presents);            // un assistant arrive ou s'en va (relais fermé avec l'assistant)
    void refuse();                          // demande avec un jeton faux

private:
    void lire(QTcpSocket *s);
    void traiterTampon(QTcpSocket *s);
    bool m_occupe = false;            // une demande est en train d'être traitée
    QString m_enCours;                // outil en train de travailler (vide : aucun) : un autre reçoit « occupé »
    qint64 m_debutEnCours = 0;        // début (ms depuis l'époque)
    QSet<QTcpSocket *> m_attente;     // connexions dont une demande attend la fin de celle-ci
    void repondre(QTcpSocket *s, int code, const QByteArray &corps, const QByteArray &type = "application/json");
    QTcpServer *m_serveur = nullptr;
    QHash<QTcpSocket *, QByteArray> m_tampons;
    quint16 m_port = 0;
    QString m_jeton, m_client;
    QSet<QTcpSocket *> m_presents;
};

} // namespace assistant
