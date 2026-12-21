@echo off
rem Create the key pair for signing Polka updates. Run once.
rem Needs Git for Windows (it brings bash and openssl).
setlocal
set "BASH=%ProgramFiles%\Git\bin\bash.exe"
if not exist "%BASH%" set "BASH=%ProgramFiles(x86)%\Git\bin\bash.exe"
if not exist "%BASH%" set "BASH=%LOCALAPPDATA%\Programs\Git\bin\bash.exe"
if not exist "%BASH%" (
    echo Git for Windows not found. Install it: winget install -e --id Git.Git
    pause
    exit /b 1
)
"%BASH%" "%~dp0make_update_key.sh"
pause
