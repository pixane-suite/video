// « Convertir en HDR… » : intensité des lumières étendues, pour les clips choisis ou tous les clips normaux du montage.
#pragma once

#include <QDialog>

class QCheckBox;
class QComboBox;

class DialogueHdr : public QDialog
{
    Q_OBJECT
public:
    // actuel : lumière déjà réglée (nits, 0 = pas converti) ; choisis / tous : nombre de clips concernés
    DialogueHdr(int actuel, int choisis, int tous, QWidget *parent = nullptr);
    int nits() const { return m_nits; } // 0 : remettre en normal
    bool tous() const;

private:
    int m_nits = 0;
    QComboBox *m_intensite;
    QCheckBox *m_tous;
};
