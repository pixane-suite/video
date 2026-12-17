#include "occupation.h"

#include "carte_ia.h"
#include "theme.h"

#include <QHelpEvent>
#include <QLocale>
#include <QPainter>
#include <QSettings>
#include <QTimer>
#include <QToolTip>

#include <pdh.h>
#include <pdhmsg.h>

#include <algorithm>
#include <map>
#include <vector>

#pragma comment(lib, "pdh.lib")

namespace occupation {

bool affichee() { return QSettings().value(QStringLiteral("affichage/occupation"), true).toBool(); }
void setAffichee(bool oui) { QSettings().setValue(QStringLiteral("affichage/occupation"), oui); }

} // namespace occupation

// --------------------------------------------------------------------------------------------- mesures (fil à part)
class MesureurOccupation : public QObject
{
    Q_OBJECT
public:
    MesureurOccupation()
    {
        for (const auto &c : carteia::cartes())
            if (c.memoire > m_memoireCarte) { // carte principale : celle qui a le plus de mémoire vidéo
                m_memoireCarte = double(c.memoire);
                m_nomCarte = QString::fromStdWString(c.nom);
            }
    }
    ~MesureurOccupation() override { fermer(); }

    void demarrer()
    {
        if (!m_minuterie) {
            m_minuterie = new QTimer(this);
            m_minuterie->setInterval(1000);
            connect(m_minuterie, &QTimer::timeout, this, &MesureurOccupation::mesurer);
        }
        m_minuterie->start();
        mesurer();
    }
    void arreter()
    {
        if (m_minuterie)
            m_minuterie->stop();
        fermer();
    }

signals:
    void mesure(const occupation::Mesure &m);

private:
    void fermer()
    {
        if (m_requete)
            PdhCloseQuery(m_requete);
        m_requete = nullptr;
        m_moteurs = m_memoireVideo = nullptr;
    }

    // les compteurs « par moteur » de la carte suivent les programmes ouverts : requête refaite toutes les 15 s
    void ouvrir()
    {
        fermer();
        if (PdhOpenQueryW(nullptr, 0, &m_requete) != ERROR_SUCCESS) {
            m_requete = nullptr;
            return;
        }
        if (PdhAddEnglishCounterW(m_requete, L"\\GPU Engine(*)\\Utilization Percentage", 0, &m_moteurs) != ERROR_SUCCESS)
            m_moteurs = nullptr;
        if (PdhAddEnglishCounterW(m_requete, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &m_memoireVideo) != ERROR_SUCCESS)
            m_memoireVideo = nullptr;
        PdhCollectQueryData(m_requete); // première lecture : les pourcentages se calculent entre deux lectures
        m_ouverture = GetTickCount64();
    }

    static std::vector<std::pair<std::wstring, double>> lire(PDH_HCOUNTER compteur)
    {
        std::vector<std::pair<std::wstring, double>> valeurs;
        if (!compteur)
            return valeurs;
        DWORD taille = 0, nombre = 0;
        if (PdhGetFormattedCounterArrayW(compteur, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &taille, &nombre, nullptr) != PDH_MORE_DATA)
            return valeurs;
        std::vector<unsigned char> tampon(taille);
        auto *elements = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(tampon.data());
        if (PdhGetFormattedCounterArrayW(compteur, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &taille, &nombre, elements) != ERROR_SUCCESS)
            return valeurs;
        for (DWORD i = 0; i < nombre; ++i)
            if (elements[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA || elements[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA)
                valeurs.emplace_back(elements[i].szName, elements[i].FmtValue.doubleValue);
        return valeurs;
    }

    void mesurer()
    {
        occupation::Mesure m;
        // processeur : temps occupé entre deux mesures
        FILETIME repos, noyau, utilisateur;
        if (GetSystemTimes(&repos, &noyau, &utilisateur)) {
            auto v = [](const FILETIME &f) { return (quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
            const quint64 r = v(repos), t = v(noyau) + v(utilisateur); // le temps noyau compte aussi le repos
            if (m_total && t > m_total)
                m.processeur = std::clamp(100.0 * (1.0 - double(r - m_repos) / double(t - m_total)), 0.0, 100.0);
            m_repos = r;
            m_total = t;
        }
        MEMORYSTATUSEX etat{};
        etat.dwLength = sizeof(etat);
        if (GlobalMemoryStatusEx(&etat)) {
            m.memoireTotale = double(etat.ullTotalPhys);
            m.memoire = double(etat.ullTotalPhys - etat.ullAvailPhys);
        }
        // carte graphique : comme le Gestionnaire des tâches, le moteur le plus occupé (somme des programmes)
        if (!m_requete || GetTickCount64() - m_ouverture > 15000)
            ouvrir();
        if (m_requete && PdhCollectQueryData(m_requete) == ERROR_SUCCESS) {
            std::map<std::wstring, double> parMoteur;
            for (const auto &[nom, valeur] : lire(m_moteurs)) {
                // « pid_1234_luid_0x…_phys_0_eng_3_engtype_3D » : moteur = tout ce qui suit le numéro du programme
                const size_t luid = nom.find(L"luid_");
                parMoteur[luid == std::wstring::npos ? nom : nom.substr(luid)] += valeur;
            }
            double max = -1;
            for (const auto &[moteur, total] : parMoteur)
                max = std::max(max, total);
            if (max >= 0)
                m.carte = std::min(max, 100.0);
            double memoire = -1;
            for (const auto &[nom, valeur] : lire(m_memoireVideo))
                memoire = std::max(memoire, valeur);
            m.memoireVideo = memoire;
        }
        m.memoireVideoTotale = m_memoireCarte;
        m.nomCarte = m_nomCarte;
        emit mesure(m);
    }

    QTimer *m_minuterie = nullptr;
    PDH_HQUERY m_requete = nullptr;
    PDH_HCOUNTER m_moteurs = nullptr, m_memoireVideo = nullptr;
    quint64 m_ouverture = 0, m_repos = 0, m_total = 0;
    double m_memoireCarte = 0;
    QString m_nomCarte;
};

// ---------------------------------------------------------------------------------------------------- affichage
Occupation::Occupation(QWidget *parent)
    : QWidget(parent)
{
    qRegisterMetaType<occupation::Mesure>("occupation::Mesure");
    m_mesureur = new MesureurOccupation;
    m_mesureur->moveToThread(&m_fil);
    connect(&m_fil, &QThread::finished, m_mesureur, &QObject::deleteLater);
    connect(m_mesureur, &MesureurOccupation::mesure, this, &Occupation::recevoir);
    m_fil.setObjectName(QStringLiteral("occupation"));
    m_fil.start(QThread::LowPriority);
}

Occupation::~Occupation()
{
    QMetaObject::invokeMethod(m_mesureur, &MesureurOccupation::arreter, Qt::BlockingQueuedConnection);
    m_fil.quit();
    m_fil.wait(3000);
}

void Occupation::montrer(bool oui)
{
    setVisible(oui);
    if (oui)
        QMetaObject::invokeMethod(m_mesureur, &MesureurOccupation::demarrer, Qt::QueuedConnection);
    else
        QMetaObject::invokeMethod(m_mesureur, &MesureurOccupation::arreter, Qt::QueuedConnection);
}

namespace {
// une jauge : nom, barre, valeur ; largeur depuis la police (jamais en pixels fixes)
struct Jauge {
    QString nom;
    double part; // 0 à 1, ou < 0 : inconnu
};
} // namespace

QSize Occupation::sizeHint() const
{
    const QFontMetrics fm(font());
    const int une = fm.horizontalAdvance(QStringLiteral("VRAM")) + fm.height() * 5 + fm.horizontalAdvance(QStringLiteral("100 %"))
                    + fm.height();
    return {une * 4, fm.height() + 4};
}

void Occupation::paintEvent(QPaintEvent *)
{
    const theme::Couleurs &c = theme::courantes();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QFontMetrics fm(font());
    const auto part = [](double a, double b) { return a >= 0 && b > 0 ? a / b : -1.0; };
    const Jauge jauges[] = {{tr("CPU"), m_mesure.processeur >= 0 ? m_mesure.processeur / 100 : -1},
                            {tr("GPU"), m_mesure.carte >= 0 ? m_mesure.carte / 100 : -1},
                            {tr("VRAM"), part(m_mesure.memoireVideo, m_mesure.memoireVideoTotale)},
                            {tr("RAM"), part(m_mesure.memoire, m_mesure.memoireTotale)}};
    const int largeurNom = fm.horizontalAdvance(QStringLiteral("VRAM")), barre = fm.height() * 5,
              largeurValeur = fm.horizontalAdvance(QStringLiteral("100 %")), espace = fm.height();
    const int une = largeurNom + barre + largeurValeur + espace;
    const int places = std::clamp((width() + espace) / une, 0, 4); // fenêtre étroite : jauges entières seulement
    int x = std::max(0, (width() - une * places) / 2); // au milieu de la place donnée
    const int haut = (height() - fm.height()) / 2, hBarre = std::max(4, fm.height() / 2);
    for (int i = 0; i < places; ++i) {
        const Jauge &j = jauges[i];
        p.setPen(QColor(c.discret));
        p.drawText(QRect(x, haut, largeurNom, fm.height()), Qt::AlignRight | Qt::AlignVCenter, j.nom);
        const QRectF fond(x + largeurNom + fm.height() / 3.0, (height() - hBarre) / 2.0, barre - fm.height() / 1.5, hBarre);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(c.pastille));
        p.drawRoundedRect(fond, hBarre / 2.0, hBarre / 2.0);
        if (j.part >= 0) {
            const double v = std::clamp(j.part, 0.0, 1.0);
            p.setBrush(QColor(v < 0.6 ? c.vert : v < 0.85 ? c.orange : c.rouge));
            QRectF plein = fond;
            plein.setWidth(std::max(hBarre * 1.0, fond.width() * v));
            p.drawRoundedRect(plein, hBarre / 2.0, hBarre / 2.0);
        }
        p.setPen(QColor(c.texte));
        p.drawText(QRect(x + largeurNom + barre, haut, largeurValeur, fm.height()), Qt::AlignRight | Qt::AlignVCenter,
                   j.part >= 0 ? QStringLiteral("%1 %").arg(qRound(std::clamp(j.part, 0.0, 1.0) * 100)) : QStringLiteral("–"));
        x += une;
    }
}

void Occupation::recevoir(const occupation::Mesure &m)
{
    m_mesure = m;
    const QLocale l;
    const auto go = [&l](double o) { return l.toString(o / (1024.0 * 1024 * 1024), 'f', 1); };
    QStringList lignes;
    if (m.processeur >= 0)
        lignes << tr("Processeur : %1 %").arg(qRound(m.processeur));
    if (m.carte >= 0)
        lignes << tr("Carte graphique : %1 % (%2)").arg(qRound(m.carte)).arg(m.nomCarte);
    if (m.memoireVideo >= 0 && m.memoireVideoTotale > 0)
        lignes << tr("Mémoire vidéo : %1 Go sur %2 Go").arg(go(m.memoireVideo), go(m.memoireVideoTotale));
    if (m.memoire >= 0)
        lignes << tr("Mémoire : %1 Go sur %2 Go").arg(go(m.memoire), go(m.memoireTotale));
    lignes << tr("Masquer : Affichage > Afficher l'occupation du PC");
    setToolTip(lignes.join(QLatin1Char('\n')));
    update();
}

#include "occupation.moc"
