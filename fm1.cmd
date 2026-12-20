@echo off
rem Elements on Windows with Docker Desktop
setlocal
cd /d "%~dp0"
set "IMAGE=konsumer/foma-toolchain"
if defined FOMA_IMAGE set "IMAGE=%FOMA_IMAGE%"
if not defined PORT set "PORT=8000"
set "CMD=%~1"
if not defined CMD set "CMD=build"
if "%CMD%"=="flash" (
  echo Use fm1 dev and the Install tab on Windows.
  exit /b 1
)
if "%CMD%"=="image" (
  docker build --platform linux/amd64 -t "%IMAGE%" .
  goto :eof
)
docker image inspect "%IMAGE%" >nul 2>&1 || docker pull --platform linux/amd64 "%IMAGE%" || exit /b 1
set RUN=docker run --rm --init --platform linux/amd64 -v "%CD%:/work"
if "%CMD%"=="build" (
  %RUN% "%IMAGE%" python3 tools/build.py
  goto :eof
)
if "%CMD%"=="test" (
  %RUN% "%IMAGE%" sh -c "python3 tools/build.py && sh tests/check.sh"
  goto :eof
)
if "%CMD%"=="dev" (
  %RUN% -p 127.0.0.1:%PORT%:%PORT% "%IMAGE%" python3 tools/build.py --dev %PORT%
  goto :eof
)
if "%CMD%"=="shell" (
  %RUN% -it "%IMAGE%" bash
  goto :eof
)
if "%CMD%"=="fmt" (
  %RUN% "%IMAGE%" sh tools/format.sh
  goto :eof
)
echo usage: fm1 test ^| dev ^| build ^| shell ^| image ^| fmt
exit /b 1
