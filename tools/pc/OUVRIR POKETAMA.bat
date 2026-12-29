@echo off
title PokeTama - Installateur prive
cd /d "%~dp0"
if not exist "fichiers\serveur.ps1" (
  echo.
  echo  Il manque le dossier "fichiers".
  echo  Fais d'abord un clic droit sur le zip, puis "Extraire tout".
  echo.
  pause
  exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -File "fichiers\serveur.ps1"
if errorlevel 1 pause
