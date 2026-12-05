// Panneau EFFETS (sous TRANSITIONS) : les effets de l'image, du son, et les ouvertures / fins (fondus). On en
// glisse un sur un clip de la ligne de temps, ou on double-clique dessus pour l'ajouter au clip choisi.
#pragma once

#include <QWidget>

class QComboBox;
class QLineEdit;
class QListWidget;

class PanneauEffets : public QWidget
{
    Q_OBJECT
public:
    static constexpr const char *TYPE_MIME = "application/x-pixane-effet";
    static constexpr const char *PREFIXE_FONDU = "fondu:"; // « fondu:<genre> » : ouverture ou fin
    explicit PanneauEffets(QWidget *parent = nullptr);

signals:
    void appliquer(const QString &id);

private:
    void filtrer();
    QLineEdit *m_recherche;
    QComboBox *m_genre;
    QListWidget *m_liste;
};
