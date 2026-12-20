@echo off
chcp 65001 > nul
REM 설치 프로그램 만들기 (Inno Setup 6.3 이상). build\GameTimer.exe를 먼저 빌드하세요.
set ISCC=iscc
where iscc >nul 2>&1 || set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
%ISCC% /Q installer\GameTimer.iss || exit /b 1
dir /b build\GameTimerPro-Setup-*.exe
