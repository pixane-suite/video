// Panneau TRANSITIONS : la liste des transitions avec un petit aperçu. On en glisse une sur une coupe de la ligne
// de temps, ou on double-clique dessus pour la poser sur la coupe la plus proche de la tête de lecture.
#pragma once

#include <QImage>
#include <QListWidget>

class PanneauTransitions : public QListWidget
{
    Q_OBJECT
public:
    static constexpr const char *TYPE_MIME = "application/x-pixane-transition";
    explicit PanneauTransitions(QWidget *parent = nullptr);

    // images montrées de part et d'autre de la coupe (nulles : photos d'exemple)
    void montrer(const QImage &avant, const QImage &apres);

signals:
    void appliquer(const QString &cle);

protected:
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override;

private:
    QImage m_avant, m_apres;
    class AnimateurVignettes *m_animation;
};
