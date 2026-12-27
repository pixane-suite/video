// Crash test de Pixane Video (singe.h) : ce que le robot sait du montage.
#include "fenetre.h"
#include "ligne_temps.h"
#include "moniteur.h"
#include "moteur.h"
#include "singe.h"

#include <QJsonDocument>
#include <QJsonObject>

void Fenetre::essaiSinge()
{
    Moteur *m = m_moteur;
    auto etat = [m] {
        QJsonObject o = m->versJson(QString());
        o.remove(QStringLiteral("position"));            // la lecture avance toute seule
        QJsonObject pr = o["profil"].toObject();         // « pas encore choisi » se relit « normal »
        if (pr.value(QStringLiteral("lumiere")).toString() == QLatin1String("sdr"))
            pr.remove(QStringLiteral("lumiere"));
        o["profil"] = pr;
        return QJsonDocument(o).toJson(QJsonDocument::Compact).replace("\"duree_fichier\":0,", "\"duree_fichier\":1,");   // fichier illisible
    };
    Singe::Prises p;
    p.etat = etat;
    p.annuler = [m] { return m->annuler(); };
    p.refaire = [m] { return m->retablir(); };
    p.controle = [etat]() -> QString {
        const QByteArray j = etat();
        const qsizetype i = j.indexOf("null");   // un nombre impossible (nan, infini) s'enregistre « null »
        return i > 0 && QByteArray("[,:").contains(j[i - 1]) ? QStringLiteral("nombre impossible : ") + QString::fromUtf8(j.mid(std::max<qsizetype>(0, i - 90), 120)) : QString();
    };
    p.relire = [m, etat](const QByteArray &j) -> QString {   // comme un projet enregistré puis rouvert
        QStringList manquants;
        const bool ok = m->depuisJson(QJsonDocument::fromJson(j).object(), QString(), &manquants);
        const QByteArray k = etat();
        return ok && k == j ? QString() : (ok ? QString() : QStringLiteral("refusé ")) + manquants.join(QLatin1Char(',')) + Singe::ecart(j, k);
    };
    p.vue = m_moniteur;
    p.ligne = m_ligneTemps;
    new Singe(this, p);
}
