@echo off
chcp 65001 > nul
REM GameTimer Pro 네이티브 빌드 (Visual Studio "x64 Native Tools Command Prompt"에서 실행)
where cl >nul 2>&1
if %errorlevel% neq 0 (
    echo cl.exe를 찾을 수 없습니다. "x64 Native Tools Command Prompt for VS"에서 실행하세요.
    exit /b 1
)
if not exist build mkdir build
rc /nologo /c 65001 /fo build\app.res res\app.rc || exit /b 1
cl /nologo /utf-8 /std:c++17 /O1 /GL /EHsc /MT /W3 /DNOMINMAX /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00 ^
   /Fobuild\ /Fe:build\GameTimer.exe ^
   src\main.cpp src\service.cpp src\agent.cpp src\ui.cpp src\ipc.cpp src\winutil.cpp src\crypto.cpp src\policy.cpp src\serialize.cpp ^
   third_party\qrcodegen\qrcodegen.c build\app.res ^
   /link /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /LTCG /OPT:REF /OPT:ICF /MANIFEST:NO ^
   comctl32.lib shell32.lib ole32.lib uuid.lib advapi32.lib bcrypt.lib netapi32.lib wtsapi32.lib userenv.lib gdi32.lib user32.lib || exit /b 1
for %%f in (build\GameTimer.exe) do echo 빌드 성공: %%f (%%~zf bytes)
