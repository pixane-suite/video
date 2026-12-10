@echo off
rem Suite Pixane : outil de l'auteur (mises a jour signees). A lancer APRES avoir fabrique l'installateur, AVANT de
rem publier : ecrit pixane-maj.json et pixane-maj.json.sig a cote de l'installateur (a joindre a la version sur GitHub).
rem La phrase secrete est tapee ici, jamais enregistree.
chcp 65001 >nul
cd /d "%~dp0"
set CHOIX=%1
if "%CHOIX%"=="" (
  echo Quel logiciel signer ?
  echo   1 = Pixane Video
  echo   2 = Pixane Photo
  echo   3 = Pixane Motion
  set /p CHOIX=Choix :
)
if "%CHOIX%"=="1" set CHOIX=video
if "%CHOIX%"=="2" set CHOIX=photo
if "%CHOIX%"=="3" set CHOIX=motion
if /i "%CHOIX%"=="video" python outils\signature_pixane.py video .
if /i "%CHOIX%"=="photo" python outils\signature_pixane.py photo "..\retouche-ia"
if /i "%CHOIX%"=="motion" python outils\signature_pixane.py motion "D:\pixane-motion"
pause
