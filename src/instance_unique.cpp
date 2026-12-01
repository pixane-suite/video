#include "instance_unique.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QThread>

#include <windows.h>

InstanceUnique::InstanceUnique(QObject *parent)
    : QObject(parent)
{
    // un nom par utilisateur de Windows ; PIXANE_ESSAI_UNIQUE : essais, avec un nom à part
    const QByteArray qui = QDir::homePath().toUtf8() + qgetenv("PIXANE_ESSAI_UNIQUE");
    m_nom = QStringLiteral("PixaneVideo-")
            + QString::fromLatin1(QCryptographicHash::hash(qui, QCryptographicHash::Sha1).toHex().left(12));
}

bool InstanceUnique::prendre(int attente)
{
    QElapsedTimer t;
    t.start();
    const std::wstring nom = (QStringLiteral("Local\\") + m_nom).toStdWString();
    for (;;) {
        const HANDLE verrou = CreateMutexW(nullptr, FALSE, nom.c_str());
        if (verrou && GetLastError() != ERROR_ALREADY_EXISTS) {
            ecouter(); // le verrou reste pris jusqu'à la fin du programme (Windows le rend)
            return true;
        }
        if (verrou)
            CloseHandle(verrou);
        if (t.elapsed() >= attente)
            return false;
        QThread::msleep(100);
    }
}

bool InstanceUnique::transmettre(const QStringList &fichiers)
{
    QStringList complets;
    for (const QString &f : fichiers)
        complets << QFileInfo(f).absoluteFilePath(); // l'autre n'a pas le même dossier courant
    // il démarre peut-être à peine : quelques essais
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < 5000) {
        QLocalSocket s;
        s.connectToServer(m_nom);
        if (!s.waitForConnected(500)) {
            QThread::msleep(200);
            continue;
        }
        AllowSetForegroundWindow(ASFW_ANY); // l'autre a le droit de passer devant
        QByteArray b;
        QDataStream d(&b, QIODevice::WriteOnly);
        d.setVersion(QDataStream::Qt_6_0);
        d << complets;
        s.write(b);
        s.flush();
        s.waitForBytesWritten(2000);
        return s.waitForReadyRead(5000) && s.readAll() == "ok";
    }
    return false;
}

void InstanceUnique::ecouter()
{
    QLocalServer::removeServer(m_nom);
    m_serveur = new QLocalServer(this);
    m_serveur->setSocketOptions(QLocalServer::UserAccessOption);
    connect(m_serveur, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *c = m_serveur->nextPendingConnection()) {
            connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
            auto lire = [this, c] {
                QDataStream d(c);
                d.setVersion(QDataStream::Qt_6_0);
                QStringList l;
                d.startTransaction();
                d >> l;
                if (!d.commitTransaction())
                    return; // pas tout arrivé
                c->write("ok");
                c->flush();
                emit demande(l);
            };
            connect(c, &QLocalSocket::readyRead, this, lire);
            if (c->bytesAvailable() > 0)
                lire();
        }
    });
    m_serveur->listen(m_nom);
}
