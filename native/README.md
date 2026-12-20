# GameTimer Pro v2.0 (네이티브)

자녀 PC 사용시간 제어 프로그램. Win32 C++ 단일 실행파일(약 300KB), 런타임 설치가 필요 없습니다.
설계 문서: [`docs/아키텍처설계_v2.0.md`](../docs/아키텍처설계_v2.0.md)

## 주요 기능

- 자녀 계정별 평일/주말 하루 사용 시간, 사용 가능 시간대(마감 시각)
- 마감 10·5·1분 전 알림(화면 토스트 + 트레이), 설정 적용·연장 알림
- 시간이 끝나면 모든 모니터 전체 화면 잠금(단축키 차단)
- 부모 암호로 해제: 30분/1시간/2시간 연장, 오늘 제한 해제
- 암호 5회 오류 시 PC 강제 종료(또는 로그오프)
- 암호 복구: 복구 코드, Windows 관리자 계정 인증
- 모바일 연동: Google/Microsoft Authenticator 6자리 코드로 연장(인터넷 불필요)
- 날짜별 사용 기록(90일)
- 자녀(표준 사용자)가 끌 수 없는 SYSTEM 서비스 구조

## 설치와 사용 (부모)

1. 자녀용 Windows 계정을 **표준 사용자**로 만듭니다. 부모 계정은 관리자여야 합니다.
2. 부모 계정에서 `GameTimer.exe`를 실행하고 설치를 승인합니다(UAC).
3. 부모 암호를 정하고, 표시되는 **복구 코드**를 기록해 둡니다.
4. 설정 화면에서 **[계정 추가...]** → 자녀 계정 선택 → 시간 설정 → **[적용]**.
5. (선택) **[모바일 연동...]**에서 부모 스마트폰 인증 앱으로 QR 코드를 스캔합니다.

설정은 시작 메뉴의 **"GameTimer Pro 설정"** 또는 자녀 화면 트레이 아이콘 → "부모 설정..."에서 엽니다.
제거: 관리자 권한으로 `GameTimer.exe /uninstall` (부모 암호 필요).

## 빌드

| 환경 | 명령 |
|---|---|
| Linux 교차 컴파일 (`apt install mingw-w64`) | `make` |
| Windows MSYS2 MinGW64 | `make CROSS=` 또는 `build_mingw.bat` |
| Visual Studio (x64 Native Tools Prompt) | `build_vs.bat` |
| 핵심 로직 테스트 (Linux g++) | `make test` |
| 암호/OTP 테스트 (Windows) | `make test-win` 후 `build/test_crypto.exe` |
| 강제 종료를 로그로만 남기는 시험 빌드 | `make DRYRUN=1` |

결과물: `build/GameTimer.exe`

### 개발용 실행 인자

| 인자 | 설명 |
|---|---|
| `/install`, `/uninstall` | 설치/제거 (관리자) |
| `/settings` | 부모 설정 |
| `/service` | 서비스 관리자가 호출 |
| `/agent` | 서비스가 자녀 세션에 실행 |
| `/service-console` | 서비스 로직을 현재 프로세스에서 실행(관리자). SYSTEM이 아니므로 자녀 세션 에이전트 자동 실행은 안 됨 |

## 데이터 위치

- 설정·사용량: `%ProgramData%\GameTimerPro\config.ini` (SYSTEM/Administrators만 접근)
- 이벤트 기록: `%ProgramData%\GameTimerPro\events.log` (인증 성공/실패, 연장, 강제 종료 등)
- 사용 기록은 이 PC 밖으로 전송되지 않습니다.

## 서드파티

- [QR Code generator library](https://www.nayuki.io/page/qr-code-generator-library) (C) Project Nayuki — MIT License (`third_party/qrcodegen/LICENSE.txt`)
