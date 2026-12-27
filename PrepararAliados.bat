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
"%~dp0extraer_modelos.exe" @aliado @enemigos mauser nagan bucket resistance1 resistance2 resistance3 resistance4 resistance5 agent1 agent4 agent5 agent8 1aresistance4 1aresistance5 scientist1 scientist2 scientist5 pilot mechanic1 mechanic2 german_soldier1 german_soldier2 german_soldier3 german_soldier4 german_soldier5 ss_elite1 ss_elite2 ss_elite3 ss_elite4 ss_elite5 russian_soldier1 russian_soldier2 russian_soldier3 russian_soldier4 russian_soldier5 NKVD6 NKVD8 NKVD9 NKVD10 GTankCrew RTankCrew 1aNKVD ghelm gcap ghat sshelm gback1 gback2 gback3 gback4 backpack rhelm1 rhelm2 rhat1 rhat4 rcap rcap2 rback1 rback8 rback9 rback10 rfpack1 rfpack2 rfpack4 rfpack5
set R=%errorlevel%
echo.
if not "%R%"=="0" (echo Falto algun modelo: mira la lista de arriba.) else (echo Listo. Ya puedes abrir el juego.)
echo Los archivos creados en scripts\research son del juego: no los compartas ni los subas.
pause
