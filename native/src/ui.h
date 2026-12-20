// 부모용 화면(인증, 최초 설정, 설정, 모바일 연동)과 공용 상태 구조
#pragma once
#include <windows.h>

#include <string>
#include <vector>

namespace gt {

// 서비스 STATUS 응답
struct AgentStatus {
    bool configured = false;
    bool controlled = false;
    bool locked = false;
    int reason = 0;
    long long remaining = -1;
    long long limitSec = -1;
    long long usedSec = 0;
    bool useWindow = false;
    std::wstring winStart, winEnd;
    int failed = 0;
    int maxFailed = 5;
    long long forcedCountdown = -1;
    bool totp = false;
    std::vector<int> warnings;
    std::wstring lockMessage;
    int noticeSeq = 0;
    std::wstring noticeText;
    std::wstring reasonText;
    bool overrideActive = false;
    int failureAction = 0;
};

bool QueryStatus(bool lockShown, AgentStatus& st);

// 응답 오류 메시지 (서비스 연결 실패 포함)
std::wstring ReplyError(const std::vector<std::wstring>& reply);

// 부모 인증. 성공 시 token. 암호 분실 시 복구(복구 코드/관리자 계정) 후 새 암호 설정까지 진행.
bool ParentAuth(HWND owner, std::wstring& token, const wchar_t* info = nullptr);
// 최초 실행: 부모 암호 정하기 + 복구 코드 표시 (관리자 권한 프로세스)
bool FirstSetup(HWND owner, std::wstring& token);
// 새 암호 입력 후 SETPW
bool ChangePasswordDialog(HWND owner, const std::wstring& token, const wchar_t* info);
void ShowRecoveryCode(HWND owner, const std::wstring& code);
void RunSettingsDialog(HWND owner, const std::wstring& token);

// /settings 진입점
int RunSettingsApp();

std::wstring CRLF(const std::wstring& s);   // \n -> \r\n (에디트 컨트롤 표시용)
std::wstring GetDlgText(HWND dlg, int id);
void Msg(HWND owner, const std::wstring& text, UINT icon = MB_ICONINFORMATION);

}  // namespace gt
