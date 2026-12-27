@echo off
rem Windows : double-clic. Fabrique SM2 Vita a partir de l'image de ton disque, posee dans Jeu\.
rem Windows: double-click. Builds SM2 Vita from the image of your own disc, placed in Jeu\.
chcp 65001 >nul
cd /d "%~dp0"
set PYTHONUTF8=1
py -3 --version >nul 2>nul
if errorlevel 1 goto python
py -3 construire.py %*
goto fin
:python
python --version >nul 2>nul
if errorlevel 1 goto absent
python construire.py %*
goto fin
:absent
echo Python 3 manque. Dans une fenetre de commande : winget install Python.Python.3.12
echo Python 3 is missing. In a command window: winget install Python.Python.3.12
:fin
pause
