@echo off
rem Fabrique l'installateur de Pixane Video : publication\installateur\Pixane-Video-Setup-<version>-64bits.exe
rem Il faut Inno Setup 7 (gratuit) : https://jrsoftware.org/isdl.php
rem La version se change dans CMakeLists.txt (project ... VERSION) avant chaque nouvel installateur.
rem   construire-installateur.cmd          installateur normal
rem   construire-installateur.cmd essai    installateur d'ESSAI (identifiant, raccourcis et registre a part)
rem Resultat detaille dans installateur.log.
cd /d "%~dp0"
setlocal
set ESSAI=
if /i "%~1"=="essai" set ESSAI=/DEssai

set ISCC=
for %%p in ("%ProgramFiles%\Inno Setup 7\ISCC.exe" "%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe" "%LocalAppData%\Programs\Inno Setup 7\ISCC.exe") do (
  if exist %%p set ISCC=%%p
)
if not defined ISCC for /f "delims=" %%i in ('where ISCC.exe 2^>nul') do set ISCC="%%i"

call :work > installateur.log 2>&1
type installateur.log | findstr /b /c:"===" /c:"ECHEC" /c:"Pixane Video" /c:"Installateur"
endlocal
goto :eof

:work
echo === Compilation ===
rem Tout recompile a neuf : un fichier perime (en-tete change) ne doit jamais etre livre.
del /s /q build\CMakeFiles\*.obj >nul 2>nul
call "%~dp0compiler.cmd"
if errorlevel 1 (
  echo ECHEC de la compilation.
  goto :eof
)
echo === Preparation des fichiers ===
python "%~dp0installateur\preparer.py"
if errorlevel 1 (
  echo ECHEC de la preparation.
  goto :eof
)
set /p VERSION=<publication\version.txt
echo === Inno Setup, version %VERSION% %ESSAI% ===
if not defined ISCC (
  echo ECHEC : Inno Setup est introuvable. Installe-le depuis https://jrsoftware.org/isdl.php puis relance ce fichier.
  goto :eof
)
%ISCC% /DAppVersion=%VERSION% %ESSAI% installateur\PixaneVideo.iss
if errorlevel 1 (
  echo ECHEC de l'installateur.
  goto :eof
)
echo Installateur fait dans publication\installateur (version %VERSION%).
goto :eof
