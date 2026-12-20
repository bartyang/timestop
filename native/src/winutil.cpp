#include "winutil.h"

#include <aclapi.h>
#include <lm.h>
#include <ntsecapi.h>
#include <sddl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wtsapi32.h>

#include "branding.h"

namespace gt {

std::string ToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring FromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n);
    return out;
}

bool ReadTextFile(const std::wstring& path, std::wstring& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    if (size.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    std::string buf((size_t)size.QuadPart, '\0');
    DWORD read = 0;
    BOOL ok = buf.empty() || ReadFile(h, &buf[0], (DWORD)buf.size(), &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    buf.resize(read);
    if (buf.size() >= 3 && (uint8_t)buf[0] == 0xEF && (uint8_t)buf[1] == 0xBB && (uint8_t)buf[2] == 0xBF) buf.erase(0, 3);
    out = FromUtf8(buf);
    return true;
}

bool WriteTextFileAtomic(const std::wstring& path, const std::wstring& text) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string data = ToUtf8(text);
    DWORD written = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr) && written == data.size();
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

int64_t UnixNow() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (int64_t)((u.QuadPart - 116444736000000000ULL) / 10000000ULL);
}

LocalNow GetLocalNow() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    LocalNow n;
    wchar_t buf[16];
    swprintf(buf, 16, L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
    n.date = buf;
    n.weekday = st.wDayOfWeek;
    n.secOfDay = st.wHour * 3600 + st.wMinute * 60 + st.wSecond;
    n.utc = UnixNow();
    return n;
}

std::wstring ExePath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    return std::wstring(buf, n);
}

static std::wstring KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) out = p;
    if (p) CoTaskMemFree(p);
    return out;
}

std::wstring DataDir() { return KnownFolder(FOLDERID_ProgramData) + L"\\" GT_DATA_DIR_NAME; }
std::wstring ConfigPath() { return DataDir() + L"\\config.ini"; }
std::wstring LogPath() { return DataDir() + L"\\events.log"; }
std::wstring InstallDir() { return KnownFolder(FOLDERID_ProgramFiles) + L"\\" GT_INSTALL_DIR_NAME; }

void LogEvent(const std::wstring& text) {
    std::wstring path = LogPath();
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa) && fa.nFileSizeLow > 512 * 1024) {
        MoveFileExW(path.c_str(), (path + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t ts[32];
    swprintf(ts, 32, L"%04d-%02d-%02d %02d:%02d:%02d ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    std::string line = ToUtf8(ts + text + L"\r\n");
    DWORD w;
    WriteFile(h, line.data(), (DWORD)line.size(), &w, nullptr);
    CloseHandle(h);
}

bool IsProcessElevatedAdmin() {
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD size = sizeof(sid);
    if (!CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, sid, &size)) return false;
    BOOL member = FALSE;
    if (!CheckTokenMembership(nullptr, sid, &member)) return false;
    return member != FALSE;
}

bool RelaunchElevated(const std::wstring& args) {
    std::wstring exe = ExePath();
    SHELLEXECUTEINFOW sei{sizeof(sei)};
    sei.lpVerb = L"runas";
    sei.lpFile = exe.c_str();
    sei.lpParameters = args.c_str();
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) != FALSE;
}

static bool TokenHasAdminGroup(HANDLE token) {
    BYTE adminSid[SECURITY_MAX_SID_SIZE];
    DWORD sidSize = sizeof(adminSid);
    if (!CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, adminSid, &sidSize)) return false;
    DWORD len = 0;
    GetTokenInformation(token, TokenGroups, nullptr, 0, &len);
    if (len == 0) return false;
    std::vector<BYTE> buf(len);
    if (!GetTokenInformation(token, TokenGroups, buf.data(), len, &len)) return false;
    auto* groups = (TOKEN_GROUPS*)buf.data();
    for (DWORD i = 0; i < groups->GroupCount; i++) {
        // UAC 필터링 토큰에서는 Administrators가 deny-only로 들어 있으므로 속성과 관계없이 소속 여부만 본다
        if (EqualSid(groups->Groups[i].Sid, adminSid)) return true;
    }
    return false;
}

bool VerifyWindowsAdmin(const std::wstring& userInput, const std::wstring& password, std::wstring& error) {
    std::wstring user = userInput, domain = L".";
    const wchar_t* domainPtr = domain.c_str();
    size_t bs = userInput.find(L'\\');
    if (bs != std::wstring::npos) {
        domain = userInput.substr(0, bs);
        user = userInput.substr(bs + 1);
        domainPtr = domain.c_str();
    } else if (userInput.find(L'@') != std::wstring::npos) {
        domainPtr = nullptr;  // UPN 형식 (Microsoft 계정: 이메일 주소)
    }
    HANDLE token = nullptr;
    if (!LogonUserW(user.c_str(), domainPtr, password.c_str(), LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT,
                    &token)) {
        error = L"Windows 계정 이름 또는 암호가 올바르지 않습니다.\n(PIN이 아니라 계정 암호를 입력해야 합니다.)";
        return false;
    }
    bool admin = TokenHasAdminGroup(token);
    CloseHandle(token);
    if (!admin) {
        error = L"관리자 계정이 아닙니다. 부모(관리자) 계정으로 인증하세요.";
        return false;
    }
    return true;
}

static std::wstring AdminGroupName() {
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD size = sizeof(sid);
    CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, sid, &size);
    wchar_t name[256], dom[256];
    DWORD n1 = 256, n2 = 256;
    SID_NAME_USE use;
    if (LookupAccountSidW(nullptr, sid, name, &n1, dom, &n2, &use)) return name;
    return L"Administrators";
}

bool IsAccountAdmin(const std::wstring& name) {
    static std::wstring adminGroup = AdminGroupName();
    LOCALGROUP_USERS_INFO_0* groups = nullptr;
    DWORD read = 0, total = 0;
    bool admin = false;
    if (NetUserGetLocalGroups(nullptr, name.c_str(), 0, LG_INCLUDE_INDIRECT, (LPBYTE*)&groups, MAX_PREFERRED_LENGTH,
                              &read, &total) == NERR_Success) {
        for (DWORD i = 0; i < read; i++) {
            if (_wcsicmp(groups[i].lgrui0_name, adminGroup.c_str()) == 0) admin = true;
        }
    }
    if (groups) NetApiBufferFree(groups);
    return admin;
}

std::vector<LocalAccount> ListLocalAccounts() {
    std::vector<LocalAccount> out;
    USER_INFO_1* info = nullptr;
    DWORD read = 0, total = 0, resume = 0;
    NET_API_STATUS st;
    do {
        st = NetUserEnum(nullptr, 1, FILTER_NORMAL_ACCOUNT, (LPBYTE*)&info, MAX_PREFERRED_LENGTH, &read, &total, &resume);
        if (st == NERR_Success || st == ERROR_MORE_DATA) {
            for (DWORD i = 0; i < read; i++) {
                if (info[i].usri1_flags & UF_ACCOUNTDISABLE) continue;
                LocalAccount a;
                a.name = info[i].usri1_name;
                a.isAdmin = (info[i].usri1_priv == USER_PRIV_ADMIN) || IsAccountAdmin(a.name);
                out.push_back(a);
            }
        }
        if (info) {
            NetApiBufferFree(info);
            info = nullptr;
        }
    } while (st == ERROR_MORE_DATA);
    return out;
}

bool EnablePrivilege(const wchar_t* name) {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool ok = LookupPrivilegeValueW(nullptr, name, &tp.Privileges[0].Luid) &&
              AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), nullptr, nullptr) &&
              GetLastError() == ERROR_SUCCESS;
    CloseHandle(token);
    return ok;
}

bool ShutdownMachine(const std::wstring& message) {
#ifdef GT_DRYRUN
    LogEvent(L"[DRYRUN] PC 강제 종료 생략: " + message);
    return true;
#else
    EnablePrivilege(SE_SHUTDOWN_NAME);
    std::wstring msg = message;
    return InitiateSystemShutdownExW(nullptr, &msg[0], 0, TRUE, FALSE,
                                     SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED) != 0;
#endif
}

bool LogoffSession(DWORD sessionId) {
#ifdef GT_DRYRUN
    LogEvent(L"[DRYRUN] 세션 로그오프 생략: " + std::to_wstring(sessionId));
    return true;
#else
    return WTSLogoffSession(WTS_CURRENT_SERVER_HANDLE, sessionId, FALSE) != 0;
#endif
}

static std::wstring UserSidString(const std::wstring& user) {
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD sidSize = sizeof(sid);
    wchar_t dom[256];
    DWORD domSize = 256;
    SID_NAME_USE use;
    if (!LookupAccountNameW(nullptr, user.c_str(), sid, &sidSize, dom, &domSize, &use)) return L"";
    LPWSTR str = nullptr;
    if (!ConvertSidToStringSidW(sid, &str)) return L"";
    std::wstring out = str;
    LocalFree(str);
    return out;
}

bool SetTaskMgrBlocked(const std::wstring& user, bool blocked) {
    std::wstring sid = UserSidString(user);
    if (sid.empty()) return false;
    HKEY root;
    if (RegOpenKeyExW(HKEY_USERS, sid.c_str(), 0, KEY_READ, &root) != ERROR_SUCCESS) return false;  // 하이브 미로드
    RegCloseKey(root);
    std::wstring path = sid + L"\\Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\System";
    HKEY key;
    if (RegCreateKeyExW(HKEY_USERS, path.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr, &key,
                        nullptr) != ERROR_SUCCESS)
        return false;
    bool ok;
    if (blocked) {
        DWORD one = 1;
        ok = RegSetValueExW(key, L"DisableTaskMgr", 0, REG_DWORD, (const BYTE*)&one, sizeof(one)) == ERROR_SUCCESS;
    } else {
        LONG r = RegDeleteValueW(key, L"DisableTaskMgr");
        ok = (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND);
    }
    RegCloseKey(key);
    return ok;
}

bool SetUsersTimeZonePrivilege(bool allow) {
    LSA_OBJECT_ATTRIBUTES oa{};
    LSA_HANDLE policy = nullptr;
    if (LsaOpenPolicy(nullptr, &oa, POLICY_CREATE_ACCOUNT | POLICY_LOOKUP_NAMES, &policy) != 0) return false;
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD size = sizeof(sid);
    CreateWellKnownSid(WinBuiltinUsersSid, nullptr, sid, &size);
    wchar_t privName[] = L"SeTimeZonePrivilege";
    LSA_UNICODE_STRING priv;
    priv.Buffer = privName;
    priv.Length = (USHORT)(wcslen(privName) * sizeof(wchar_t));
    priv.MaximumLength = priv.Length + sizeof(wchar_t);
    NTSTATUS st = allow ? LsaAddAccountRights(policy, sid, &priv, 1) : LsaRemoveAccountRights(policy, sid, FALSE, &priv, 1);
    LsaClose(policy);
    // 이미 권한이 없는 경우(STATUS_OBJECT_NAME_NOT_FOUND)도 목적 달성으로 본다
    return st == 0 || st == (NTSTATUS)0xC0000034L;
}

bool CreateProtectedDataDir() {
    std::wstring dir = DataDir();
    PSECURITY_DESCRIPTOR sd = nullptr;
    // 상속 차단: SYSTEM, Administrators만 모든 권한. 자녀(표준 사용자)는 읽기조차 불가.
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)", SDDL_REVISION_1,
                                                              &sd, nullptr))
        return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa), sd, FALSE};
    bool ok = CreateDirectoryW(dir.c_str(), &sa) || GetLastError() == ERROR_ALREADY_EXISTS;
    if (ok) {
        BOOL present = FALSE, defaulted = FALSE;
        PACL dacl = nullptr;
        GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted);
        std::wstring d = dir;
        SetNamedSecurityInfoW(&d[0], SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                              nullptr, nullptr, dacl, nullptr);
    }
    LocalFree(sd);
    return ok;
}

static void SetSafeBoot(bool enable) {
    const wchar_t* keys[] = {L"SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Minimal\\" GT_SERVICE_NAME,
                             L"SYSTEM\\CurrentControlSet\\Control\\SafeBoot\\Network\\" GT_SERVICE_NAME};
    for (auto k : keys) {
        if (enable) {
            HKEY h;
            if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, k, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &h, nullptr) == ERROR_SUCCESS) {
                const wchar_t v[] = L"Service";
                RegSetValueExW(h, nullptr, 0, REG_SZ, (const BYTE*)v, sizeof(v));
                RegCloseKey(h);
            }
        } else {
            RegDeleteKeyW(HKEY_LOCAL_MACHINE, k);
        }
    }
}

bool InstallService(const std::wstring& exePath, std::wstring& error) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!scm) {
        error = L"서비스 관리자를 열 수 없습니다: " + LastErrorText();
        return false;
    }
    std::wstring cmd = L"\"" + exePath + L"\" /service";
    SC_HANDLE svc = CreateServiceW(scm, GT_SERVICE_NAME, GT_SERVICE_DISPLAY, SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS,
                                   SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, cmd.c_str(), nullptr, nullptr, nullptr,
                                   nullptr, nullptr);
    if (!svc && GetLastError() == ERROR_SERVICE_EXISTS) {
        svc = OpenServiceW(scm, GT_SERVICE_NAME, SERVICE_ALL_ACCESS);
        if (svc)
            ChangeServiceConfigW(svc, SERVICE_NO_CHANGE, SERVICE_AUTO_START, SERVICE_NO_CHANGE, cmd.c_str(), nullptr,
                                 nullptr, nullptr, nullptr, nullptr, GT_SERVICE_DISPLAY);
    }
    if (!svc) {
        error = L"서비스를 만들 수 없습니다: " + LastErrorText();
        CloseServiceHandle(scm);
        return false;
    }
    std::wstring desc = L"자녀 계정의 PC 사용 시간을 제한합니다. 중지하려면 관리자 권한과 부모 암호가 필요합니다.";
    SERVICE_DESCRIPTIONW sd{&desc[0]};
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_DESCRIPTION, &sd);

    // 비정상 종료 시 1초 후 자동 재시작
    SC_ACTION actions[3] = {{SC_ACTION_RESTART, 1000}, {SC_ACTION_RESTART, 1000}, {SC_ACTION_RESTART, 5000}};
    SERVICE_FAILURE_ACTIONSW fa{};
    fa.dwResetPeriod = 86400;
    fa.cActions = 3;
    fa.lpsaActions = actions;
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_FAILURE_ACTIONS, &fa);
    SERVICE_FAILURE_ACTIONS_FLAG flag{TRUE};
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_FAILURE_ACTIONS_FLAG, &flag);

    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    SetSafeBoot(true);  // 안전 모드에서도 동작 (안전 모드로 우회 방지)
    return true;
}

bool IsServiceInstalled() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return false;
    SC_HANDLE svc = OpenServiceW(scm, GT_SERVICE_NAME, SERVICE_QUERY_STATUS);
    bool ok = svc != nullptr;
    if (svc) CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return ok;
}

bool StartGuardService() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return false;
    SC_HANDLE svc = OpenServiceW(scm, GT_SERVICE_NAME, SERVICE_START | SERVICE_QUERY_STATUS);
    bool ok = false;
    if (svc) {
        ok = StartServiceW(svc, 0, nullptr) || GetLastError() == ERROR_SERVICE_ALREADY_RUNNING;
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return ok;
}

bool UninstallService(std::wstring& error) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!scm) {
        error = LastErrorText();
        return false;
    }
    SC_HANDLE svc = OpenServiceW(scm, GT_SERVICE_NAME, SERVICE_STOP | DELETE | SERVICE_QUERY_STATUS);
    if (!svc) {
        CloseServiceHandle(scm);
        SetSafeBoot(false);
        return true;
    }
    SERVICE_STATUS ss;
    ControlService(svc, SERVICE_CONTROL_STOP, &ss);
    for (int i = 0; i < 50; i++) {
        if (!QueryServiceStatus(svc, &ss) || ss.dwCurrentState == SERVICE_STOPPED) break;
        Sleep(200);
    }
    bool ok = DeleteService(svc) || GetLastError() == ERROR_SERVICE_MARKED_FOR_DELETE;
    if (!ok) error = LastErrorText();
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    SetSafeBoot(false);
    return ok;
}

static std::wstring ShortcutPath() {
    return KnownFolder(FOLDERID_CommonPrograms) + L"\\" GT_PRODUCT_NAME L" 설정.lnk";
}

bool CreateStartMenuShortcut(const std::wstring& exePath) {
    HRESULT init = CoInitialize(nullptr);
    IShellLinkW* link = nullptr;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&link))) {
        link->SetPath(exePath.c_str());
        link->SetArguments(L"/settings");
        link->SetDescription(GT_PRODUCT_NAME L" 부모 설정");
        IPersistFile* pf = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&pf))) {
            ok = SUCCEEDED(pf->Save(ShortcutPath().c_str(), TRUE));
            pf->Release();
        }
        link->Release();
    }
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}

void RemoveStartMenuShortcut() { DeleteFileW(ShortcutPath().c_str()); }

static const wchar_t kUninstallRoot[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\";

bool RegisterUninstallEntry(const std::wstring& exePath) {
    // 64비트 exe이므로 기본(64비트) 레지스트리 보기에 기록된다. HKLM이라 표준 사용자(자녀)는 수정할 수 없다.
    HKEY key = nullptr;
    std::wstring path = std::wstring(kUninstallRoot) + GT_UNINSTALL_KEY;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    auto setStr = [&](const wchar_t* name, const std::wstring& v) {
        return RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t))) ==
               ERROR_SUCCESS;
    };
    auto setDword = [&](const wchar_t* name, DWORD v) {
        return RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v)) == ERROR_SUCCESS;
    };
    std::wstring dir = exePath.substr(0, exePath.find_last_of(L'\\'));
    bool ok = setStr(L"DisplayName", GT_PRODUCT_NAME) && setStr(L"DisplayVersion", GT_VERSION) &&
              setStr(L"DisplayIcon", exePath + L",0") && setStr(L"UninstallString", L"\"" + exePath + L"\" /uninstall") &&
              setStr(L"InstallLocation", dir) && setDword(L"NoModify", 1) && setDword(L"NoRepair", 1);
    if (*GT_PUBLISHER) setStr(L"Publisher", GT_PUBLISHER);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExW(exePath.c_str(), GetFileExInfoStandard, &fa))
        setDword(L"EstimatedSize", (DWORD)((fa.nFileSizeLow + 1023) / 1024));  // KB
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t date[16];
    swprintf(date, 16, L"%04u%02u%02u", st.wYear, st.wMonth, st.wDay);
    setStr(L"InstallDate", date);
    RegCloseKey(key);
    return ok;
}

void RemoveUninstallEntry() {
    std::wstring path = std::wstring(kUninstallRoot) + GT_UNINSTALL_KEY;
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, path.c_str());
}

std::wstring LastErrorText(DWORD err) {
    wchar_t* msg = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                   err, 0, (LPWSTR)&msg, 0, nullptr);
    std::wstring out = msg ? msg : L"";
    if (msg) LocalFree(msg);
    while (!out.empty() && (out.back() == L'\n' || out.back() == L'\r')) out.pop_back();
    return out + L" (" + std::to_wstring(err) + L")";
}

}  // namespace gt

// libstdc++의 상세 종료 처리기는 C++ 이름 해석기(약 50KB)를 끌어온다. 예외를 쓰지 않으므로 단순 종료로 대체.
#ifdef __GLIBCXX__
namespace __gnu_cxx {
void __verbose_terminate_handler() { abort(); }
}  // namespace __gnu_cxx
#endif
