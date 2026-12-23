@echo off
chcp 65001 >nul
cd /d "%~dp0"
if not exist dados mkdir dados
where g++ >nul 2>nul
if errorlevel 1 (
  echo Compilador g++ nao encontrado.
  echo Instale MSYS2 e siga o README.txt.
  pause
  exit /b 1
)
g++ -std=c++17 -O2 -Wall -Wextra src\main.cpp -o ControleClinicaEquina.exe -lsqlite3 -lbcrypt
if errorlevel 1 (
  echo Erro ao compilar. Confira dependencias no README.txt.
  pause
  exit /b 1
)
ControleClinicaEquina.exe
pause
