@echo off
chcp 65001 > nul
REM GameTimer Pro 네이티브 빌드 (MSYS2 MinGW64 또는 MinGW-w64가 PATH에 있어야 함)
where g++ >nul 2>&1
if %errorlevel% neq 0 (
    echo g++를 찾을 수 없습니다. MSYS2 ^(https://www.msys2.org^) 설치 후 "pacman -S mingw-w64-x86_64-gcc make"
    exit /b 1
)
if not exist build mkdir build
windres -c 65001 res/app.rc -O coff -o build/app_res.o || exit /b 1
gcc -std=c99 -Os -c third_party/qrcodegen/qrcodegen.c -o build/qrcodegen.o || exit /b 1
g++ -std=c++17 -Os -Wall -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -D__USE_MINGW_ANSI_STDIO=0 -DNOMINMAX ^
    -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections ^
    -o build/GameTimer.exe src/main.cpp src/service.cpp src/agent.cpp src/ui.cpp src/ipc.cpp src/winutil.cpp ^
    src/crypto.cpp src/policy.cpp src/serialize.cpp build/qrcodegen.o build/app_res.o ^
    -municode -mwindows -static -s -Wl,--gc-sections ^
    -lcomctl32 -lshell32 -lole32 -luuid -ladvapi32 -lbcrypt -lnetapi32 -lwtsapi32 -luserenv -lgdi32 -luser32 || exit /b 1
for %%f in (build\GameTimer.exe) do echo 빌드 성공: %%f (%%~zf bytes)
