// Fichiers tenus ouverts : tant que l'objet existe, Windows refuse de les effacer ou de les renommer (lecture et écriture
// restent permises à tous). MLT referme un fichier qu'il n'a pas encore lu : on ne peut pas compter sur lui pour ça.
#pragma once

#include <QDir>
#include <QString>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

class FichierTenu
{
public:
    explicit FichierTenu(const QString &chemin)
    {
#ifdef Q_OS_WIN
        m_h = CreateFileW(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(chemin).utf16()), GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
#else
        Q_UNUSED(chemin)
#endif
    }
    ~FichierTenu()
    {
#ifdef Q_OS_WIN
        if (m_h != INVALID_HANDLE_VALUE)
            CloseHandle(m_h);
#endif
    }
    FichierTenu(const FichierTenu &) = delete;
    FichierTenu &operator=(const FichierTenu &) = delete;

private:
#ifdef Q_OS_WIN
    HANDLE m_h = INVALID_HANDLE_VALUE;
#endif
};
