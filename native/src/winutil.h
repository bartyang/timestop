// Windows 시스템 기능 모음 (서비스/설치/인증/종료)
#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "policy.h"

namespace gt {

std::string ToUtf8(const std::wstring& s);
std::wstring FromUtf8(const std::string& s);

bool ReadTextFile(const std::wstring& path, std::wstring& out);
bool WriteTextFileAtomic(const std::wstring& path, const std::wstring& text);

LocalNow GetLocalNow();
int64_t UnixNow();

std::wstring ExePath();
std::wstring DataDir();      // %ProgramData%\GameTimerPro
std::wstring ConfigPath();   // DataDir\config.ini
std::wstring InstallDir();   // %ProgramFiles%\GameTimerPro
std::wstring LogPath();      // DataDir\events.log

void LogEvent(const std::wstring& text);  // 서비스 이벤트 기록(부모 확인용)

bool IsProcessElevatedAdmin();
bool RelaunchElevated(const std::wstring& args);  // UAC 승인 후 같은 exe를 관리자 권한으로 실행

// Windows 관리자 계정 인증 (암호 복구용). 계정 암호가 맞고 Administrators 그룹 소속이면 true.
bool VerifyWindowsAdmin(const std::wstring& user, const std::wstring& password, std::wstring& error);

struct LocalAccount {
    std::wstring name;
    bool isAdmin = false;
};
std::vector<LocalAccount> ListLocalAccounts();
bool IsAccountAdmin(const std::wstring& name);

bool EnablePrivilege(const wchar_t* name);
bool ShutdownMachine(const std::wstring& message);
bool LogoffSession(DWORD sessionId);

// 자녀 계정 작업 관리자 차단 (해당 사용자의 레지스트리 하이브가 로드되어 있어야 함)
bool SetTaskMgrBlocked(const std::wstring& user, bool blocked);

// 표준 사용자의 시간대 변경 권한 제거/복원 (시간대 변경으로 마감 시각을 피하는 우회 차단)
bool SetUsersTimeZonePrivilege(bool allow);

// 설치 관련
bool CreateProtectedDataDir();   // SYSTEM/Administrators만 접근
bool InstallService(const std::wstring& exePath, std::wstring& error);
bool UninstallService(std::wstring& error);
bool IsServiceInstalled();
bool StartGuardService();
bool CreateStartMenuShortcut(const std::wstring& exePath);
void RemoveStartMenuShortcut();
// 제어판 '프로그램 제거'(설정 > 앱) 목록 등록. 제거 명령은 "<exe>" /uninstall (부모 암호 필요)
bool RegisterUninstallEntry(const std::wstring& exePath);
void RemoveUninstallEntry();

std::wstring LastErrorText(DWORD err = GetLastError());

}  // namespace gt
