// 배포처별로 바꾸는 표시 정보. 코드에는 기관명/제품명을 직접 쓰지 않고 여기서만 정의한다.
// 외부 배포판을 만들 때 이 파일만 수정해서 빌드한다.
#pragma once

#define GT_PRODUCT_NAME      L"GameTimer Pro"
#define GT_PRODUCT_NAME_A    "GameTimer Pro"
#define GT_PUBLISHER         L""            // 예: L"OO기관" (비워 두면 표시 안 함)
#define GT_VERSION           L"2.0.0"
#define GT_VERSION_A         "2.0.0"
#define GT_SUPPORT_TEXT      L""            // 예: L"문의: help@example.com"

// 내부 식별자 (설치 후 바꾸면 기존 설치와 호환되지 않음)
#define GT_SERVICE_NAME      L"GameTimerGuard"
#define GT_SERVICE_DISPLAY   L"GameTimer Pro 사용시간 제어 서비스"
#define GT_PIPE_NAME         L"\\\\.\\pipe\\GameTimerGuard"
#define GT_DATA_DIR_NAME     L"GameTimerPro"      // %ProgramData%\GameTimerPro
#define GT_INSTALL_DIR_NAME  L"GameTimerPro"      // %ProgramFiles%\GameTimerPro
#define GT_EXE_NAME          L"GameTimer.exe"
#define GT_OTP_ISSUER_A      "GameTimer"
