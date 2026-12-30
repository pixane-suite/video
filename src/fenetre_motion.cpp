// « Modifier dans Pixane Motion » : un clip vidéo du montage part dans Pixane Motion (projet .pixmot créé tout seul, rangé à
// côté du projet), puis son image revient à la même place. La vidéo d'origine n'est jamais modifiée.
#include "fenetre.h"

#include "journal_bord.h"
#include "ligne_temps.h"
#include "medias.h"
#include "moteur.h"
#include "projets_motion.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QScopeGuard>
#include <QStatusBar>
#include <QTimer>

#include <algorithm>
#include <cmath>

void Fenetre::clipMotion(int id, int action)
{
    if (m_motionOccupe)
        return;
    m_moteur->pause();
    if (action == 0) {
        modifierDansMotion(id);
        return;
    }
    const LienMotion lien = m_moteur->clip(id).motion;
    if (lien.vide())
        return;
    if (m_moteur->clipVerrouille(id)) {
        statusBar()->showMessage(tr("Cette piste est verrouillée."), 6000);
    } else if (action == 2) {
        if (m_moteur->revenirOrigine(id))
            statusBar()->showMessage(tr("La vidéo d'origine est revenue. Le projet Pixane Motion est gardé sur le disque."), 8000);
        else
            QMessageBox::information(this, tr("Revenir au clip d'origine"),
                                     tr("La vidéo d'origine est introuvable :\n%1").arg(QDir::toNativeSeparators(lien.origine)));
    } else if (!QFileInfo::exists(lien.projet)) {
        QMessageBox::information(this, tr("Mettre à jour depuis Pixane Motion"),
                                 tr("Le projet Pixane Motion de ce clip est introuvable :\n%1").arg(QDir::toNativeSeparators(lien.projet)));
    } else {
        majClipMotion(lien.projet);
    }
}

void Fenetre::modifierDansMotion(int id)
{
    const QString titre = tr("Modifier dans Pixane Motion");
    const ClipPose c = m_moteur->clip(id);
    if (!c.id)
        return;
    auto refuser = [&](const QString &texte) { QMessageBox::information(this, titre, texte); };
    auto ouvrir = [&](const QString &projet) {
        if (!projets_motion::ouvrirDansMotion(projet)) {
            refuser(tr("Impossible d'ouvrir Pixane Motion."));
            return;
        }
        statusBar()->showMessage(tr("Dans Pixane Motion : modifiez, enregistrez (Ctrl+S), puis revenez ici."), 12000);
    };
    if (projets_motion::dossierMotion().isEmpty()) {
        refuser(tr("Pixane Motion (Suite Pixane) doit être installé sur cet ordinateur."));
        return;
    }
    if (!c.motion.vide()) { // déjà parti une fois : le même projet se rouvre
        if (QFileInfo::exists(c.motion.projet))
            ouvrir(c.motion.projet);
        else
            refuser(tr("Le projet Pixane Motion de ce clip est introuvable :\n%1\n\nPour repartir de la vidéo : « Revenir au clip "
                       "d'origine », puis « Modifier dans Pixane Motion ».").arg(QDir::toNativeSeparators(c.motion.projet)));
        return;
    }
    if (c.estTitre || c.estSon || c.estImage || c.fusionne()) {
        refuser(tr("Seul un clip vidéo peut partir dans Pixane Motion."));
        return;
    }
    if (m_moteur->clipVerrouille(id)) {
        statusBar()->showMessage(tr("Cette piste est verrouillée."), 6000);
        return;
    }
    if (std::abs(c.vitesse - 1) > 1e-6 || c.inverse || c.figee >= 0) {
        refuser(tr("Ce clip a une vitesse changée, une marche arrière ou une image figée : remettez-le à sa vitesse normale, "
                   "modifiez-le dans Pixane Motion, puis changez sa vitesse au retour."));
        return;
    }
    if (c.effets.detourer || !c.effets.textes.isEmpty()) {
        refuser(tr("Ce clip a un détourage ou un élément enlevé par l'IA, calculés pour la vidéo d'origine : ils ne peuvent pas "
                   "suivre dans Pixane Motion. Retirez-les d'abord."));
        return;
    }
    InfosMedia infos = m_medias->infos(c.chemin);
    if (!infos.valide)
        infos = m_moteur->analyser(c.chemin);
    if (!infos.valide || infos.largeur <= 0 || infos.hauteur <= 0) {
        refuser(tr("Cette vidéo est illisible."));
        return;
    }
    if (!infos.lumiere.isEmpty()) {
        refuser(tr("Cette vidéo est en HDR : Pixane Motion ne garderait pas ses lumières. Pour le moment, seules les vidéos normales "
                   "peuvent y partir."));
        return;
    }
    if (m_projet.isEmpty()) {
        QMessageBox q(QMessageBox::Question, titre,
                      tr("Le projet Pixane Motion se range à côté de votre projet Pixane Video. Enregistrez d'abord votre projet."),
                      QMessageBox::Cancel, this);
        QPushButton *oui = q.addButton(tr("Enregistrer…"), QMessageBox::AcceptRole);
        q.setDefaultButton(oui);
        q.exec();
        if (q.clickedButton() != oui || !enregistrerProjet(false))
            return;
    }

    projets_motion::ClipVideo v;
    v.fichier = c.chemin;
    v.nom = c.nom.isEmpty() ? QFileInfo(c.chemin).completeBaseName() : QFileInfo(c.nom).completeBaseName();
    v.taille = QSize(infos.largeur, infos.hauteur);
    v.affichee = m_moteur->tailleAffichee(c.chemin).toSize();
    v.ips = m_moteur->ips();
    v.ipsFichier = infos.ips > 0 ? infos.ips : v.ips;
    v.entree = c.entree;
    v.sortie = c.sortie;
    v.dureeSource = c.dureeSource;
    v.bits = infos.bits;
    v.son = !infos.codecAudio.isEmpty();
    v.marge = int(std::ceil(v.ips)); // une seconde, ou de quoi couvrir les transitions du clip
    for (const TransitionPose &t : m_moteur->transitions())
        if (t.gauche == id || t.droite == id)
            v.marge = std::max(v.marge, t.duree);

    // ProRes 4444 : environ 5,3 bits par pixel ; prévenir pour un long clip
    const double octets = double(v.affichee.width()) * v.affichee.height() * (c.sortie - c.entree + 1 + 2 * v.marge) * 5.3 / 8;
    if (octets > 5e9) {
        QMessageBox q(QMessageBox::Question, titre,
                      tr("Ce clip est long : au retour, le fichier calculé prendra environ %1 dans le dossier de travail.\n\nCouper le "
                         "clip pour n'envoyer que le passage utile est plus rapide.").arg(QLocale().formattedDataSize(qint64(octets))),
                      QMessageBox::Cancel, this);
        QPushButton *oui = q.addButton(tr("Envoyer quand même"), QMessageBox::AcceptRole);
        q.exec();
        if (q.clickedButton() != oui)
            return;
    }

    const QFileInfo fp(m_projet);
    const QString dossier = fp.absoluteDir().filePath(fp.completeBaseName() + QStringLiteral(" - Pixane Motion"));
    LienMotion lien;
    lien.projet = projets_motion::creerPourClip(v, dossier, &lien.decalage);
    if (lien.projet.isEmpty()) {
        refuser(tr("Impossible d'écrire dans le dossier :\n%1").arg(QDir::toNativeSeparators(dossier)));
        return;
    }
    lien.origine = c.chemin;
    lien.empreinte = projets_motion::contenu(lien.projet); // rien à calculer tant que le projet n'a pas changé
    if (!m_moteur->lierMotion(id, lien))
        return;
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "clip envoyé dans Pixane Motion");
    ouvrir(lien.projet);
}

bool Fenetre::majClipMotion(const QString &projet)
{
    if (m_motionOccupe)
        return false;
    m_motionOccupe = true;
    const auto fin = qScopeGuard([this] { m_motionOccupe = false; });
    const QString empreinte = projets_motion::contenu(projet);
    const QString rendu = projets_motion::calculer(projet, this);
    if (rendu.isEmpty())
        return false;
    int refuses = 0;
    const int n = m_moteur->remplacerParMotion(projet, rendu, empreinte, &refuses);
    if (refuses)
        QMessageBox::information(this, tr("Mettre à jour depuis Pixane Motion"),
                                 tr("%n clip(s) n'ont pas pu être mis à jour : ils sont plus longs que l'animation de Pixane Motion, ou "
                                    "leur vitesse a changé. Raccourcissez-les, ou allongez la composition dans Pixane Motion.",
                                    nullptr, refuses));
    if (n)
        statusBar()->showMessage(tr("Clip mis à jour depuis Pixane Motion (%n clip(s) du montage).", nullptr, n), 8000);
    return n > 0;
}

void Fenetre::retourDeMotion()
{
    if (m_motionOccupe || !m_ouvertureProjet.isEmpty() || QApplication::activeModalWidget() || QApplication::activePopupWidget()) {
        if (!m_motionAttend) { // un menu ou une fenêtre est ouvert : la question viendra après
            m_motionAttend = true;
            QTimer::singleShot(1000, this, [this] {
                m_motionAttend = false;
                retourDeMotion();
            });
        }
        return;
    }
    QSet<QString> vus;
    for (const ClipPose &c : m_moteur->clipsDeplies()) {
        if (c.motion.vide() || vus.contains(c.motion.projet))
            continue;
        vus.insert(c.motion.projet);
        const QString e = projets_motion::contenu(c.motion.projet);
        if (e.isEmpty() || e == c.motion.empreinte || m_motionVus.contains(c.motion.projet + e))
            continue;
        m_motionVus.insert(c.motion.projet + e); // proposé une seule fois pour ce contenu
        m_moteur->pause();
        QMessageBox q(QMessageBox::Question, tr("Mettre à jour depuis Pixane Motion"),
                      tr("« %1 » a été modifié dans Pixane Motion. Mettre à jour le clip du montage ?")
                          .arg(QFileInfo(c.motion.projet).completeBaseName()),
                      QMessageBox::NoButton, this);
        QPushButton *oui = q.addButton(tr("Mettre à jour"), QMessageBox::AcceptRole);
        q.addButton(tr("Plus tard"), QMessageBox::RejectRole);
        q.setDefaultButton(oui);
        q.exec();
        if (q.clickedButton() == oui)
            majClipMotion(c.motion.projet);
    }
}
