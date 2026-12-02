@echo off
rem Suite Pixane : outil de l'auteur (mises a jour signees). Cree la cle de signature, UNE SEULE FOIS pour toute la
rem Suite. La phrase secrete est tapee ici, jamais enregistree. La cle privee (chiffree) va dans %USERPROFILE%\Pixane-cle,
rem la cle publique dans Pixane Video et, s'il est a cote, dans Pixane Photo (..\retouche-ia).
chcp 65001 >nul
cd /d "%~dp0"
set PHOTO=
if exist "..\retouche-ia\pixane\__init__.py" set PHOTO="..\retouche-ia\pixane\cle-publique-maj.pem"
python outils\signature_pixane.py cle "ressources\cle-publique-maj.pem" %PHOTO%
pause
