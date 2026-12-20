// GameTimer Pro (네이티브) 진입점
//
//   GameTimer.exe                 설치되어 있으면 부모 설정, 아니면 설치 안내
//   GameTimer.exe /install        설치 (관리자 권한, UAC 자동 요청)
//   GameTimer.exe /install /setup 설치 프로그램(Inno Setup)이 호출: 안내 확인 창 생략, 종료 코드로 결과 전달
//   GameTimer.exe /uninstall      제거 (관리자 권한 + 부모 암호)
//   GameTimer.exe /settings       부모 설정
//   GameTimer.exe /service        Windows 서비스로 실행 (서비스 관리자가 호출)
//   GameTimer.exe /agent          자녀 세션 잠금화면/트레이 (서비스가 호출)
//   GameTimer.exe /service-console 개발용: 서비스 로직을 현재 프로세스에서 실행
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <string>

#include "branding.h"
#include "ipc.h"
#include "ui.h"
#include "winutil.h"

namespace gt {
int RunService();
int RunServiceForeground();
int RunAgent();
}  // namespace gt

using namespace gt;

// /install, /uninstall 종료 코드 (설치 프로그램이 결과를 판단할 때 사용)
// installer/GameTimer.iss 의 EXIT_* 값과 같게 유지한다.
enum : int { kExitOk = 0, kExitError = 1, kExitCancelled = 2, kExitNeedsRestart = 3 };

static bool WaitForService(int ms) {
    for (int waited = 0; waited < ms; waited += 250) {
        std::vector<std::wstring> r;
        if (PipeRequest({L"PING"}, r, 500) && !r.empty() && r[0] == L"OK") return true;
        Sleep(250);
    }
    return false;
}

static int Install(bool fromSetup) {
    if (!IsProcessElevatedAdmin()) {
        if (!RelaunchElevated(fromSetup ? L"/install /setup" : L"/install")) {
            Msg(nullptr, L"설치하려면 관리자(부모) 계정의 승인이 필요합니다.", MB_ICONWARNING);
            return kExitCancelled;
        }
        return kExitOk;
    }
    // 설치 프로그램은 같은 안내를 마법사 첫 화면에 보여 주므로 확인 창을 생략한다.
    if (!fromSetup && MessageBoxW(nullptr,
                    GT_PRODUCT_NAME L"를 설치합니다.\n\n"
                    L"• 자녀 계정은 '표준 사용자', 부모 계정은 '관리자'여야 합니다.\n"
                    L"• 제어 서비스가 Windows 시작 시 자동으로 실행되며, 자녀 계정으로는 끌 수 없습니다.\n"
                    L"• 표준 사용자의 시간대 변경 권한을 제거합니다(시간 조작 방지).\n"
                    L"• 사용 기록은 이 PC 안에만 저장되며 외부로 전송되지 않습니다.\n\n계속할까요?",
                    GT_PRODUCT_NAME L" 설치", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
        return kExitCancelled;

    std::wstring dir = InstallDir();
    std::wstring target = dir + L"\\" GT_EXE_NAME;
    std::wstring self = ExePath();
    std::wstring err;

    CreateDirectoryW(dir.c_str(), nullptr);
    if (_wcsicmp(self.c_str(), target.c_str()) != 0) {
        // 업데이트 설치: 서비스를 멈추고 파일 교체
        if (IsServiceInstalled()) {
            SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
            SC_HANDLE svc = scm ? OpenServiceW(scm, GT_SERVICE_NAME, SERVICE_STOP | SERVICE_QUERY_STATUS) : nullptr;
            if (svc) {
                SERVICE_STATUS ss;
                ControlService(svc, SERVICE_CONTROL_STOP, &ss);
                for (int i = 0; i < 50 && QueryServiceStatus(svc, &ss) && ss.dwCurrentState != SERVICE_STOPPED; i++) Sleep(200);
                CloseServiceHandle(svc);
            }
            if (scm) CloseServiceHandle(scm);
            Sleep(500);
        }
        bool copied = CopyFileW(self.c_str(), target.c_str(), FALSE) != 0;
        if (!copied) {
            // 자녀 세션의 에이전트가 기존 파일을 쓰고 있으면 이름을 바꿔 두고 교체 (실행 중인 파일도 이름 변경은 가능)
            std::wstring old = target + L".old";
            DeleteFileW(old.c_str());
            if (MoveFileExW(target.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                MoveFileExW(old.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
                copied = CopyFileW(self.c_str(), target.c_str(), FALSE) != 0;
            }
        }
        if (!copied) {
            Msg(nullptr, L"프로그램 파일을 복사하지 못했습니다:\n" + target + L"\n" + LastErrorText(), MB_ICONERROR);
            return kExitError;
        }
    }
    if (!CreateProtectedDataDir()) {
        Msg(nullptr, L"설정 폴더를 만들지 못했습니다: " + LastErrorText(), MB_ICONERROR);
        return kExitError;
    }
    if (!InstallService(target, err)) {
        Msg(nullptr, err, MB_ICONERROR);
        return kExitError;
    }
    SetUsersTimeZonePrivilege(false);
    CreateStartMenuShortcut(target);
    RegisterUninstallEntry(target);  // 서비스가 시작되지 않더라도 부모가 '프로그램 제거'로 정리할 수 있게 먼저 등록
    if (!StartGuardService() || !WaitForService(10000)) {
        Msg(nullptr, L"서비스를 시작하지 못했습니다. PC를 다시 시작한 뒤 시작 메뉴의 '" GT_PRODUCT_NAME L" 설정'을 실행하세요.",
            MB_ICONWARNING);
        return kExitNeedsRestart;  // 서비스는 등록됨: 다시 시작하면 자동 실행된다
    }

    AgentStatus st;
    std::wstring token;
    if (QueryStatus(false, st) && !st.configured) {
        if (!FirstSetup(nullptr, token)) {
            // 서비스는 설치되었으므로 설치 자체는 성공으로 본다.
            Msg(nullptr, L"부모 암호를 정하지 않았습니다.\n시작 메뉴의 '" GT_PRODUCT_NAME L" 설정'에서 다시 진행하세요.", MB_ICONWARNING);
            return kExitOk;
        }
    } else if (!ParentAuth(nullptr, token, L"업데이트 설치가 완료되었습니다. 설정을 확인하려면 부모 암호를 입력하세요.")) {
        return kExitOk;
    }
    Msg(nullptr, L"설치가 완료되었습니다.\n\n이어서 나오는 설정 화면에서 [계정 추가...]로 자녀 계정을 등록하고\n사용 시간을 정한 뒤 [적용]을 누르세요.\n\n"
                 L"부모 설정은 시작 메뉴의 '" GT_PRODUCT_NAME L" 설정'에서 언제든 열 수 있습니다.");
    RunSettingsDialog(nullptr, token);
    return kExitOk;
}

static int Uninstall() {
    if (!IsProcessElevatedAdmin()) {
        if (!RelaunchElevated(L"/uninstall")) {
            Msg(nullptr, L"제거하려면 관리자 권한이 필요합니다.", MB_ICONWARNING);
            return kExitCancelled;
        }
        return kExitOk;
    }
    AgentStatus st;
    if (QueryStatus(false, st) && st.configured) {
        std::wstring token;
        if (!ParentAuth(nullptr, token, L"프로그램을 제거하려면 부모 암호를 입력하세요.")) return kExitCancelled;
    }
    if (MessageBoxW(nullptr, GT_PRODUCT_NAME L"를 제거할까요?\n모든 자녀 계정의 사용시간 제어가 해제됩니다.",
                    GT_PRODUCT_NAME L" 제거", MB_YESNO | MB_ICONWARNING) != IDYES)
        return kExitCancelled;
    std::wstring err;
    if (!UninstallService(err)) {
        Msg(nullptr, L"서비스를 제거하지 못했습니다: " + err, MB_ICONERROR);
        return kExitError;
    }
    SetUsersTimeZonePrivilege(true);
    RemoveStartMenuShortcut();
    RemoveUninstallEntry();
    if (MessageBoxW(nullptr, L"설정과 사용 기록도 삭제할까요?\n(아니요를 누르면 다시 설치할 때 그대로 사용됩니다.)",
                    GT_PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES) {
        std::wstring d = DataDir();
        for (const wchar_t* f : {L"\\config.ini", L"\\config.ini.bak", L"\\config.ini.tmp", L"\\events.log", L"\\events.log.old"})
            DeleteFileW((d + f).c_str());
        RemoveDirectoryW(d.c_str());
    }
    std::wstring target = InstallDir() + L"\\" GT_EXE_NAME;
    if (_wcsicmp(ExePath().c_str(), target.c_str()) == 0) {
        MoveFileExW(target.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        MoveFileExW(InstallDir().c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    } else {
        DeleteFileW(target.c_str());
        RemoveDirectoryW(InstallDir().c_str());
    }
    Msg(nullptr, L"제거가 완료되었습니다.\n자녀 계정의 작업 관리자 차단은 다음 로그인 때 풀립니다.");
    return kExitOk;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    auto arg = [&](int i) {
        std::wstring a = argc > i ? argv[i] : L"";
        for (auto& c : a) c = (wchar_t)towlower(c);
        if (!a.empty() && a[0] == L'-') a[0] = L'/';
        return a;
    };
    std::wstring cmd = arg(1);

    if (cmd == L"/service") return RunService();

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_DATE_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icc);

    if (cmd == L"/agent") return RunAgent();
    if (cmd == L"/service-console") return RunServiceForeground();
    if (cmd == L"/install") return Install(arg(2) == L"/setup");
    if (cmd == L"/uninstall") return Uninstall();
    if (cmd == L"/settings") return RunSettingsApp();

    if (!IsServiceInstalled()) {
        if (MessageBoxW(nullptr,
                        GT_PRODUCT_NAME L"가 아직 설치되지 않았습니다.\n지금 설치할까요? (관리자 권한 필요)",
                        GT_PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES)
            return Install(false);
        return 0;
    }
    return RunSettingsApp();
}
