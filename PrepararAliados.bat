@echo off
cd /d "%~dp0"
if not exist "Environments\level01a.pc" (
  echo Este archivo tiene que estar en la carpeta del juego, junto a SniperElite.exe
  pause
  exit /b 1
)
if not exist scripts mkdir scripts
echo Preparando los modelos con tu copia del juego. Puede tardar un poco...
echo.
"%~dp0extraer_modelos.exe" @aliado mauser nagan bucket resistance1 resistance2 resistance3 resistance4 resistance5 agent1 agent4 agent5 agent8 1aresistance4 1aresistance5 scientist1 scientist2 scientist5 pilot mechanic1 mechanic2
set R=%errorlevel%
echo.
if not "%R%"=="0" (echo Falto algun modelo: mira la lista de arriba.) else (echo Listo. Ya puedes abrir el juego.)
echo Los archivos creados en scripts\research son del juego: no los compartas ni los subas.
pause
