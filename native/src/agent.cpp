// 자녀 세션에서 동작하는 에이전트 (서비스가 실행/재실행한다)
//  - 트레이 아이콘: 남은 시간, 부모 설정, 지금 잠금
//  - 마감 전 알림(토스트 + 트레이 풍선), 설정 적용 알림
//  - 전체 화면 잠금: 모든 모니터를 덮고, 단축키 차단, 부모 인증/복구/모바일 OTP
// 잠금 여부 판단은 모두 서비스가 한다. 에이전트를 강제로 끄면 서비스가 다시 띄우고,
// 잠금 화면이 계속 확인되지 않으면 서비스가 세션을 로그오프한다.
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <vector>

#include "branding.h"
#include "ipc.h"
#include "policy.h"
#include "resource.h"
#include "serialize.h"
#include "ui.h"
#include "winutil.h"

namespace gt {

namespace {

const UINT WM_TRAY = WM_APP + 1;
const UINT TIMER_POLL = 1;
const UINT TIMER_TOPMOST = 2;
const UINT TIMER_TOAST = 3;

enum MenuId { ID_MENU_SETTINGS = 40001, ID_MENU_LOCK, ID_MENU_ABOUT };

enum LockCtl {
    IDL_EDIT1 = 2001, IDL_EDIT2, IDL_OK, IDL_OTP, IDL_FORGOT, IDL_ADMIN, IDL_BACK, IDL_SKIP,
    IDL_OPT30, IDL_OPT60, IDL_OPT120, IDL_OPTUNLIM, IDL_OPTSETTINGS, IDL_OPTKEEP,
    IDL_PROMPT, IDL_ERROR, IDL_ATTEMPTS,
};

enum class Mode { Password, Otp, Recovery, Admin, NewPw, Options, Forced };

HINSTANCE g_inst;
HWND g_main;
UINT g_taskbarCreated;
NOTIFYICONDATAW g_nid{};
AgentStatus g_st;
bool g_haveStatus = false;
long long g_prevRemaining = -1;
int g_lastNoticeSeq = 0;
bool g_startupShown = false;
int g_pollFailures = 0;
int g_notControlled = 0;
double g_scale = 1.0;
HHOOK g_hook = nullptr;

int S(int v) { return (int)(v * g_scale + 0.5); }

// ───────── 키보드 차단 ─────────

LRESULT CALLBACK KeyboardHook(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        auto* k = (KBDLLHOOKSTRUCT*)lp;
        if (!(k->flags & LLKHF_INJECTED)) {
            bool alt = (k->flags & LLKHF_ALTDOWN) != 0;
            bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
            switch (k->vkCode) {
            case VK_LWIN:
            case VK_RWIN:
            case VK_APPS:
                return 1;
            case VK_TAB:
            case VK_F4:
            case VK_SPACE:
                if (alt) return 1;
                break;
            case VK_ESCAPE:
                if (alt || ctrl) return 1;
                break;
            }
        }
    }
    return CallNextHookEx(g_hook, code, wp, lp);
}

// ───────── 토스트 알림 ─────────

HWND g_toast = nullptr;
std::wstring g_toastTitle, g_toastText;
HFONT g_fontToastTitle = nullptr, g_fontToast = nullptr;

LRESULT CALLBACK ToastProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(32, 40, 52));
        FillRect(dc, &rc, bg);
        DeleteObject(bg);
        RECT bar{0, 0, S(6), rc.bottom};
        HBRUSH accent = CreateSolidBrush(RGB(255, 152, 0));
        FillRect(dc, &bar, accent);
        DeleteObject(accent);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT t{S(20), S(12), rc.right - S(12), S(42)};
        SelectObject(dc, g_fontToastTitle);
        DrawTextW(dc, g_toastTitle.c_str(), -1, &t, DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT b{S(20), S(46), rc.right - S(12), rc.bottom - S(8)};
        SelectObject(dc, g_fontToast);
        SetTextColor(dc, RGB(220, 226, 232));
        DrawTextW(dc, g_toastText.c_str(), -1, &b, DT_WORDBREAK);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONUP:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_TIMER:
        if (wp == TIMER_TOAST) {
            KillTimer(hwnd, TIMER_TOAST);
            ShowWindow(hwnd, SW_HIDE);
        }
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ShowToast(const std::wstring& title, const std::wstring& text, UINT timeoutMs) {
    if (!g_toast) return;
    g_toastTitle = title;
    g_toastText = text;
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = S(380), h = S(120);
    SetWindowPos(g_toast, HWND_TOPMOST, work.right - w - S(16), work.bottom - h - S(16), w, h,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_toast, nullptr, TRUE);
    KillTimer(g_toast, TIMER_TOAST);
    if (timeoutMs) SetTimer(g_toast, TIMER_TOAST, timeoutMs, nullptr);
    MessageBeep(MB_ICONWARNING);
}

void Balloon(const std::wstring& title, const std::wstring& text) {
    g_nid.uFlags = NIF_INFO;
    wcsncpy(g_nid.szInfoTitle, title.c_str(), 63);
    g_nid.szInfoTitle[63] = 0;
    wcsncpy(g_nid.szInfo, text.c_str(), 255);
    g_nid.szInfo[255] = 0;
    g_nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

// ───────── 잠금 화면 ─────────

class LockScreen {
public:
    bool Visible() const { return primary_ != nullptr; }

    void Show() {
        if (primary_) return;
        mode_ = Mode::Password;
        token_.clear();
        Create();
        if (!g_hook) g_hook = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardHook, g_inst, 0);
        LogEvent(L"[agent] 잠금 화면 표시");
    }

    void Hide() {
        if (!primary_) return;
        Destroy();
        if (g_hook) {
            UnhookWindowsHookEx(g_hook);
            g_hook = nullptr;
        }
        SecureZero();
        token_.clear();
    }

    void Update(const AgentStatus& st) {
        if (!primary_) return;
        if (st.forcedCountdown >= 0) {
            if (mode_ != Mode::Forced) SetMode(Mode::Forced);
            std::wstring t = L"부모 암호를 " + std::to_wstring(st.maxFailed) + L"회 잘못 입력했습니다.\n" +
                             std::to_wstring(st.forcedCountdown) + L"초 후 컴퓨터를 " +
                             (st.failureAction == 1 ? L"로그오프합니다." : L"종료합니다.");
            SetWindowTextW(prompt_, CRLF(t).c_str());
        } else if (mode_ == Mode::Forced) {
            SetMode(Mode::Password);
        }
        UpdateAttempts(st);
        ShowWindow(btnOtp_, (mode_ == Mode::Password && st.totp) ? SW_SHOW : SW_HIDE);
        InvalidateRect(primary_, nullptr, FALSE);
    }

    void Rebuild() {
        if (!primary_) return;
        Mode m = mode_;
        Destroy();
        Create();
        SetMode(m);
    }

    void KeepOnTop() {
        if (!primary_) return;
        for (HWND c : covers_) SetWindowPos(c, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(primary_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        HWND fg = GetForegroundWindow();
        DWORD pid = 0;
        if (fg) GetWindowThreadProcessId(fg, &pid);
        if (pid != GetCurrentProcessId()) ForceForeground();
    }

    LRESULT Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

private:
    HWND primary_ = nullptr;
    std::vector<HWND> covers_;
    Mode mode_ = Mode::Password;
    std::wstring token_;
    HFONT fTitle_ = nullptr, fBig_ = nullptr, fText_ = nullptr, fUi_ = nullptr;
    HBRUSH bg_ = nullptr;
    HWND prompt_ = nullptr, edit1_ = nullptr, edit2_ = nullptr, ok_ = nullptr, err_ = nullptr, attempts_ = nullptr;
    HWND btnOtp_ = nullptr, btnForgot_ = nullptr, btnAdmin_ = nullptr, btnBack_ = nullptr, btnSkip_ = nullptr;
    HWND opts_[6] = {};
    RECT mon_{};

    void ForceForeground() {
        // 다른 창이 앞에 있으면 Alt 입력을 흉내 내 포그라운드 잠금을 풀고 잠금 화면을 앞으로 가져온다
        INPUT in[2] = {};
        in[0].type = INPUT_KEYBOARD;
        in[0].ki.wVk = VK_MENU;
        in[1] = in[0];
        in[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
        SetForegroundWindow(primary_);
        SetFocus(edit1_ && IsWindowVisible(edit1_) ? edit1_ : primary_);
    }

    HWND Child(const wchar_t* cls, const wchar_t* text, DWORD style, int id, HFONT font) {
        HWND h = CreateWindowExW(0, cls, text, WS_CHILD | style, 0, 0, 10, 10, primary_, (HMENU)(INT_PTR)id, g_inst, nullptr);
        SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
        return h;
    }

    static LRESULT CALLBACK EditSubclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ref) {
        if (msg == WM_KEYDOWN && wp == VK_RETURN) {
            PostMessageW((HWND)ref, WM_COMMAND, IDL_OK, 0);
            return 0;
        }
        if (msg == WM_CHAR && (wp == L'\r' || wp == L'\n')) return 0;
        return DefSubclassProc(h, msg, wp, lp);
    }

    void Create();
    void Destroy() {
        for (HWND c : covers_) DestroyWindow(c);
        covers_.clear();
        if (primary_) DestroyWindow(primary_);
        primary_ = nullptr;
        for (HFONT* f : {&fTitle_, &fBig_, &fText_, &fUi_})
            if (*f) {
                DeleteObject(*f);
                *f = nullptr;
            }
        if (bg_) {
            DeleteObject(bg_);
            bg_ = nullptr;
        }
    }
    void SecureZero() {
        if (edit1_ && IsWindow(edit1_)) SetWindowTextW(edit1_, L"");
        if (edit2_ && IsWindow(edit2_)) SetWindowTextW(edit2_, L"");
    }
    void Layout();
    void SetMode(Mode m);
    void UpdateAttempts(const AgentStatus& st);
    void OnOk();
    void OnOption(int id);
    void Paint(HDC dc);
    void SetError(const std::wstring& e) { SetWindowTextW(err_, CRLF(e).c_str()); }
};

LockScreen g_lock;

LRESULT CALLBACK LockWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) { return g_lock.Proc(hwnd, msg, wp, lp); }

struct MonitorList {
    std::vector<MONITORINFO> items;
};

BOOL CALLBACK EnumMon(HMONITOR m, HDC, LPRECT, LPARAM lp) {
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(m, &mi);
    ((MonitorList*)lp)->items.push_back(mi);
    return TRUE;
}

void LockScreen::Create() {
    MonitorList ml;
    EnumDisplayMonitors(nullptr, nullptr, EnumMon, (LPARAM)&ml);
    if (ml.items.empty()) {
        MONITORINFO mi{sizeof(mi)};
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        mi.dwFlags = MONITORINFOF_PRIMARY;
        ml.items.push_back(mi);
    }
    bg_ = CreateSolidBrush(RGB(24, 33, 45));
    fTitle_ = CreateFontW(-S(40), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");
    fBig_ = CreateFontW(-S(22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");
    fText_ = CreateFontW(-S(18), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");
    fUi_ = CreateFontW(-S(16), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");

    for (auto& mi : ml.items) {
        const RECT& r = mi.rcMonitor;
        bool isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) && !primary_;
        HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, isPrimary ? L"GTLock" : L"GTLockCover", GT_PRODUCT_NAME,
                                 WS_POPUP, r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, g_inst,
                                 nullptr);
        if (isPrimary) {
            primary_ = h;
            mon_ = r;
        } else {
            covers_.push_back(h);
        }
    }
    if (!primary_) {  // 주 모니터 정보를 못 얻은 경우 첫 화면을 주 화면으로
        primary_ = covers_.front();
        covers_.erase(covers_.begin());
        SetClassLongPtrW(primary_, GCLP_HBRBACKGROUND, 0);
    }

    prompt_ = Child(L"STATIC", L"", SS_CENTER, IDL_PROMPT, fBig_);
    edit1_ = Child(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD, IDL_EDIT1, fBig_);
    edit2_ = Child(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD, IDL_EDIT2, fBig_);
    ok_ = Child(L"BUTTON", L"잠금 해제", WS_TABSTOP | BS_DEFPUSHBUTTON, IDL_OK, fBig_);
    err_ = Child(L"STATIC", L"", SS_CENTER, IDL_ERROR, fUi_);
    attempts_ = Child(L"STATIC", L"", SS_CENTER, IDL_ATTEMPTS, fUi_);
    btnOtp_ = Child(L"BUTTON", L"모바일 인증코드", WS_TABSTOP, IDL_OTP, fUi_);
    btnForgot_ = Child(L"BUTTON", L"암호를 잊으셨나요?", WS_TABSTOP, IDL_FORGOT, fUi_);
    btnAdmin_ = Child(L"BUTTON", L"관리자 계정으로 인증", WS_TABSTOP, IDL_ADMIN, fUi_);
    btnBack_ = Child(L"BUTTON", L"뒤로", WS_TABSTOP, IDL_BACK, fUi_);
    btnSkip_ = Child(L"BUTTON", L"건너뛰기", WS_TABSTOP, IDL_SKIP, fUi_);
    const wchar_t* optText[6] = {L"30분 더 사용", L"1시간 더 사용", L"2시간 더 사용", L"오늘 제한 해제", L"부모 설정 열기", L"잠금 유지"};
    for (int i = 0; i < 6; i++) opts_[i] = Child(L"BUTTON", optText[i], WS_TABSTOP, IDL_OPT30 + i, fBig_);
    SetWindowSubclass(edit1_, EditSubclass, 1, (DWORD_PTR)primary_);
    SetWindowSubclass(edit2_, EditSubclass, 1, (DWORD_PTR)primary_);

    Layout();
    SetMode(Mode::Password);
    for (HWND c : covers_) ShowWindow(c, SW_SHOW);
    ShowWindow(primary_, SW_SHOW);
    ForceForeground();
    SetTimer(primary_, TIMER_TOPMOST, 300, nullptr);
}

void LockScreen::Layout() {
    int w = mon_.right - mon_.left, h = mon_.bottom - mon_.top;
    int pw = std::min(S(460), w - S(40));
    int x = (w - pw) / 2;
    int y = h / 2 + S(10);
    MoveWindow(prompt_, x - S(100), y, pw + S(200), S(64), TRUE);
    y += S(70);
    MoveWindow(edit1_, x, y, pw, S(40), TRUE);
    MoveWindow(edit2_, x, y + S(48), pw, S(40), TRUE);
    int yOk = y + S(100);
    MoveWindow(ok_, x, yOk, pw, S(44), TRUE);
    MoveWindow(err_, x - S(60), yOk + S(52), pw + S(120), S(48), TRUE);
    MoveWindow(attempts_, x - S(60), yOk + S(100), pw + S(120), S(24), TRUE);
    int yl = yOk + S(132);
    int bw = (pw - S(16)) / 3;
    MoveWindow(btnOtp_, x, yl, bw, S(32), TRUE);
    MoveWindow(btnForgot_, x + bw + S(8), yl, bw, S(32), TRUE);
    MoveWindow(btnAdmin_, x + bw + S(8), yl, bw, S(32), TRUE);
    MoveWindow(btnBack_, x + 2 * (bw + S(8)), yl, bw, S(32), TRUE);
    MoveWindow(btnSkip_, x + 2 * (bw + S(8)), yl, bw, S(32), TRUE);
    int ow = (pw - S(10)) / 2;
    for (int i = 0; i < 6; i++)
        MoveWindow(opts_[i], x + (i % 2) * (ow + S(10)), y + (i / 2) * S(54), ow, S(46), TRUE);
}

void LockScreen::SetMode(Mode m) {
    mode_ = m;
    SecureZero();
    SetError(L"");
    auto show = [](HWND h, bool v) { ShowWindow(h, v ? SW_SHOW : SW_HIDE); };
    bool input = (m != Mode::Options && m != Mode::Forced);
    bool two = (m == Mode::Admin || m == Mode::NewPw);
    show(edit1_, input);
    show(edit2_, input && two);
    show(ok_, input);
    show(err_, m != Mode::Forced);
    show(attempts_, input && m != Mode::NewPw);
    show(btnOtp_, m == Mode::Password && g_st.totp);
    show(btnForgot_, m == Mode::Password);
    show(btnAdmin_, m == Mode::Recovery);
    show(btnBack_, m == Mode::Otp || m == Mode::Recovery || m == Mode::Admin);
    show(btnSkip_, m == Mode::NewPw);
    for (HWND o : opts_) show(o, m == Mode::Options);

    // 입력칸 형태: 암호는 가림, 코드/계정은 표시
    bool hide1 = (m == Mode::Password || m == Mode::NewPw);
    SendMessageW(edit1_, EM_SETPASSWORDCHAR, hide1 ? (WPARAM)L'\x25CF' : 0, 0);
    SendMessageW(edit2_, EM_SETPASSWORDCHAR, (WPARAM)L'\x25CF', 0);
    const wchar_t* cue1 = L"";
    const wchar_t* cue2 = L"";
    const wchar_t* prompt = L"";
    const wchar_t* okText = L"확인";
    std::wstring otpPrompt;
    switch (m) {
    case Mode::Password:
        prompt = L"부모님이 암호를 입력하면 잠금을 해제할 수 있습니다.";
        cue1 = L"부모 암호";
        okText = L"잠금 해제";
        break;
    case Mode::Otp:
        prompt = L"부모님 스마트폰 인증 앱에 표시된 6자리 코드를 입력하세요.";
        cue1 = L"6자리 인증코드";
        break;
    case Mode::Recovery:
        prompt = L"복구 코드(20자리)를 입력하세요.";
        cue1 = L"XXXXX-XXXXX-XXXXX-XXXXX";
        break;
    case Mode::Admin:
        prompt = L"이 PC의 Windows 관리자(부모) 계정으로 인증하세요.";
        cue1 = L"관리자 계정 이름";
        cue2 = L"계정 암호 (PIN 아님)";
        break;
    case Mode::NewPw:
        prompt = L"인증되었습니다. 새 부모 암호를 정하세요.";
        cue1 = L"새 암호 (4자 이상)";
        cue2 = L"새 암호 확인";
        okText = L"저장";
        break;
    case Mode::Options:
        prompt = L"부모 인증 완료. 어떻게 할까요?";
        break;
    case Mode::Forced:
        prompt = L"";
        break;
    }
    SetWindowTextW(prompt_, prompt);
    SetWindowTextW(ok_, okText);
    SendMessageW(edit1_, EM_SETCUEBANNER, TRUE, (LPARAM)cue1);
    SendMessageW(edit2_, EM_SETCUEBANNER, TRUE, (LPARAM)cue2);
    InvalidateRect(primary_, nullptr, TRUE);
    if (input) SetFocus(edit1_);
}

void LockScreen::UpdateAttempts(const AgentStatus& st) {
    int left = std::max(0, st.maxFailed - st.failed);
    std::wstring t = L"남은 시도 " + std::to_wstring(left) + L"회 · 모두 틀리면 컴퓨터가 " +
                     (st.failureAction == 1 ? L"로그오프됩니다." : L"종료됩니다.");
    SetWindowTextW(attempts_, t.c_str());
}

void LockScreen::OnOk() {
    std::wstring a = GetDlgText(primary_, IDL_EDIT1);
    std::wstring b = GetDlgText(primary_, IDL_EDIT2);
    std::vector<std::wstring> r;
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    auto fail = [&]() {
        std::wstring e = ReplyError(r);
        SetError(e);
        SecureZero();
        SetFocus(edit1_);
        AgentStatus st;
        if (QueryStatus(true, st)) {
            g_st = st;
            Update(st);
        }
    };
    switch (mode_) {
    case Mode::Password:
        if (a.empty()) return;
        if (PipeRequest({L"AUTH", L"PW", a}, r) && r[0] == L"OK" && r.size() >= 2) {
            token_ = r[1];
            SetMode(Mode::Options);
        } else {
            fail();
        }
        break;
    case Mode::Otp:
        if (PipeRequest({L"OTP", a}, r) && r[0] == L"OK") {
            SetError(L"인증되었습니다.");
            PostMessageW(g_main, WM_TIMER, TIMER_POLL, 0);
        } else {
            fail();
        }
        break;
    case Mode::Recovery:
        if (PipeRequest({L"AUTH", L"RECOVERY", a}, r) && r[0] == L"OK" && r.size() >= 2) {
            token_ = r[1];
            SetMode(Mode::NewPw);
        } else {
            fail();
        }
        break;
    case Mode::Admin:
        if (PipeRequest({L"AUTH", L"ADMIN", a, b}, r) && r[0] == L"OK" && r.size() >= 2) {
            token_ = r[1];
            SetMode(Mode::NewPw);
        } else {
            fail();
        }
        break;
    case Mode::NewPw:
        if (a.size() < 4) {
            SetError(L"암호는 4자 이상이어야 합니다.");
            return;
        }
        if (a != b) {
            SetError(L"암호 확인이 일치하지 않습니다.");
            SetWindowTextW(edit2_, L"");
            return;
        }
        if (PipeRequest({L"SETPW", token_, a}, r) && r[0] == L"OK") {
            SetMode(Mode::Options);
            SetError(L"새 부모 암호가 저장되었습니다.");
        } else {
            SetError(ReplyError(r));
        }
        break;
    default:
        break;
    }
}

void LockScreen::OnOption(int id) {
    std::vector<std::wstring> r;
    int minutes = 0;
    switch (id) {
    case IDL_OPT30: minutes = 30; break;
    case IDL_OPT60: minutes = 60; break;
    case IDL_OPT120: minutes = 120; break;
    case IDL_OPTUNLIM: minutes = -1; break;
    case IDL_OPTSETTINGS: minutes = 10; break;  // 설정하는 동안 10분 허용
    case IDL_OPTKEEP:
        token_.clear();
        SetMode(Mode::Password);
        return;
    }
    if (!PipeRequest({L"EXTEND", token_, L"", std::to_wstring(minutes)}, r) || r[0] != L"OK") {
        SetError(ReplyError(r));
        if (r.size() >= 2 && r[1].find(L"인증이 만료") != std::wstring::npos) {
            token_.clear();
            SetMode(Mode::Password);
        }
        return;
    }
    std::wstring tok = token_;
    Hide();
    PostMessageW(g_main, WM_TIMER, TIMER_POLL, 0);
    if (id == IDL_OPTSETTINGS) RunSettingsDialog(nullptr, tok);
}

void LockScreen::Paint(HDC dc) {
    RECT rc;
    GetClientRect(primary_, &rc);
    FillRect(dc, &rc, bg_);
    SetBkMode(dc, TRANSPARENT);
    int w = rc.right, h = rc.bottom;
    int y = h / 2 - S(300);
    if (y < S(20)) y = S(20);

    SelectObject(dc, fTitle_);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT r1{0, y, w, y + S(60)};
    const wchar_t* title = g_st.reason == (int)LockReason::Manual ? L"컴퓨터가 잠겼습니다" : L"컴퓨터 사용 시간이 끝났습니다";
    DrawTextW(dc, title, -1, &r1, DT_CENTER | DT_SINGLELINE);

    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t clock[64];
    swprintf(clock, 64, L"%02d:%02d   ·   오늘 사용 %ls", st.wHour, st.wMinute, FormatDuration(g_st.usedSec).c_str());
    SelectObject(dc, fText_);
    SetTextColor(dc, RGB(160, 176, 192));
    RECT r2{0, y + S(70), w, y + S(100)};
    DrawTextW(dc, clock, -1, &r2, DT_CENTER | DT_SINGLELINE);

    SelectObject(dc, fBig_);
    SetTextColor(dc, RGB(255, 196, 0));
    RECT r3{S(40), y + S(112), w - S(40), y + S(146)};
    DrawTextW(dc, g_st.reasonText.c_str(), -1, &r3, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(dc, fText_);
    SetTextColor(dc, RGB(230, 236, 242));
    int mw = std::min(S(760), w - S(80));
    RECT r4{(w - mw) / 2, y + S(160), (w + mw) / 2, h / 2};
    DrawTextW(dc, g_st.lockMessage.c_str(), -1, &r4, DT_CENTER | DT_WORDBREAK);

    if (*GT_PUBLISHER || *GT_SUPPORT_TEXT) {
        std::wstring foot = std::wstring(GT_PUBLISHER) + L"  " + GT_SUPPORT_TEXT;
        SelectObject(dc, fUi_);
        SetTextColor(dc, RGB(110, 124, 140));
        RECT r5{0, h - S(40), w, h - S(10)};
        DrawTextW(dc, foot.c_str(), -1, &r5, DT_CENTER | DT_SINGLELINE);
    }
}

LRESULT LockScreen::Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    bool isPrimary = (hwnd == primary_);
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (isPrimary) {
            // 깜빡임 방지용 더블 버퍼
            RECT rc;
            GetClientRect(hwnd, &rc);
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
            HGDIOBJ old = SelectObject(mem, bmp);
            Paint(mem);
            BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        } else {
            RECT rc;
            GetClientRect(hwnd, &rc);
            HBRUSH b = CreateSolidBrush(RGB(24, 33, 45));
            FillRect(dc, &rc, b);
            DeleteObject(b);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetBkColor(dc, RGB(24, 33, 45));
        HWND ctl = (HWND)lp;
        SetTextColor(dc, ctl == err_ ? RGB(255, 120, 110) : ctl == attempts_ ? RGB(150, 164, 180) : RGB(255, 255, 255));
        return (LRESULT)bg_;
    }
    case WM_COMMAND:
        if (!isPrimary) break;
        switch (LOWORD(wp)) {
        case IDOK:
        case IDL_OK: OnOk(); break;
        case IDL_OTP: SetMode(Mode::Otp); break;
        case IDL_FORGOT: SetMode(Mode::Recovery); break;
        case IDL_ADMIN: SetMode(Mode::Admin); break;
        case IDL_BACK: SetMode(Mode::Password); break;
        case IDL_SKIP: SetMode(Mode::Options); break;
        default:
            if (LOWORD(wp) >= IDL_OPT30 && LOWORD(wp) <= IDL_OPTKEEP) OnOption(LOWORD(wp));
        }
        return 0;
    case WM_TIMER:
        if (wp == TIMER_TOPMOST) KeepOnTop();
        return 0;
    case WM_LBUTTONDOWN:
        if (!isPrimary && primary_) ForceForeground();
        return 0;
    case WM_DISPLAYCHANGE:
        if (isPrimary) PostMessageW(g_main, WM_DISPLAYCHANGE, 0, 0);
        return 0;
    case WM_CLOSE:
        return 0;  // 닫기 무시
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_CLOSE || (wp & 0xFFF0) == SC_MINIMIZE || (wp & 0xFFF0) == SC_MOVE) return 0;
        break;
    case WM_QUERYENDSESSION:
        return TRUE;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ───────── 트레이 / 상태 폴링 ─────────

void UpdateTray() {
    std::wstring tip = GT_PRODUCT_NAME;
    if (g_haveStatus && g_st.controlled) {
        if (g_st.locked) tip += L"\n잠김";
        else tip += L"\n남은 시간: " + FormatDuration(g_st.remaining);
    }
    g_nid.uFlags = NIF_TIP;
    wcsncpy(g_nid.szTip, tip.c_str(), 127);
    g_nid.szTip[127] = 0;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

void AddTray() {
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_main;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                    GetSystemMetrics(SM_CYSMICON), 0);
    wcscpy(g_nid.szTip, GT_PRODUCT_NAME);
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void Poll() {
    AgentStatus st;
    if (!QueryStatus(g_lock.Visible(), st)) {
        // 서비스가 제거/중지되면 잠시 후 종료
        if (++g_pollFailures >= 15) PostQuitMessage(0);
        return;
    }
    g_pollFailures = 0;
    g_st = st;
    g_haveStatus = true;

    if (!st.controlled) {
        if (g_lock.Visible()) g_lock.Hide();
        if (++g_notControlled >= 3) PostQuitMessage(0);  // 제어 대상에서 빠지면 종료
        return;
    }
    g_notControlled = 0;

    if (st.locked) {
        if (!g_lock.Visible()) g_lock.Show();
        g_lock.Update(st);
        if (g_toast) ShowWindow(g_toast, SW_HIDE);
    } else {
        if (g_lock.Visible()) {
            g_lock.Hide();
            Balloon(GT_PRODUCT_NAME, L"잠금이 해제되었습니다. 남은 시간: " + FormatDuration(st.remaining));
        }
        // 마감 전 알림
        int w = CrossedWarning(st.warnings, g_prevRemaining, st.remaining);
        if (w > 0) {
            std::wstring title = L"사용 종료 " + std::to_wstring(w) + L"분 전입니다";
            std::wstring body = std::to_wstring(w) + L"분 후 컴퓨터가 잠깁니다. 하던 작업을 저장하세요.";
            ShowToast(title, body, w <= 1 ? 0 : 15000);
            Balloon(title, body);
        } else if (g_prevRemaining > 30 && st.remaining >= 0 && st.remaining <= 30) {
            ShowToast(L"곧 잠깁니다", L"30초 후 컴퓨터가 잠깁니다. 지금 저장하세요.", 0);
        }
        g_prevRemaining = st.remaining;
    }
    if (st.locked) g_prevRemaining = -1;

    if (!g_startupShown) {
        g_startupShown = true;
        std::wstring t = L"사용시간 제어가 적용 중입니다.\n";
        if (st.locked) t += L"지금은 사용할 수 없는 시간입니다.";
        else t += L"오늘 남은 시간: " + FormatDuration(st.remaining);
        if (st.useWindow) t += L"\n사용 가능 시간: " + st.winStart + L" ~ " + st.winEnd;
        Balloon(GT_PRODUCT_NAME, t);
        g_lastNoticeSeq = st.noticeSeq;
    } else if (st.noticeSeq != g_lastNoticeSeq) {
        g_lastNoticeSeq = st.noticeSeq;
        if (!st.noticeText.empty()) {
            Balloon(GT_PRODUCT_NAME, st.noticeText);
            if (!st.locked) ShowToast(L"부모님 알림", st.noticeText, 12000);
        }
    }
    UpdateTray();
}

void ShowTrayMenu() {
    HMENU m = CreatePopupMenu();
    std::wstring line1 = L"남은 시간: " + (g_st.locked ? std::wstring(L"잠김") : FormatDuration(g_st.remaining));
    std::wstring line2 = L"오늘 사용: " + FormatDuration(g_st.usedSec);
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, line1.c_str());
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, line2.c_str());
    if (g_st.useWindow) {
        std::wstring line3 = L"사용 가능: " + g_st.winStart + L" ~ " + g_st.winEnd;
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, line3.c_str());
    }
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_MENU_SETTINGS, L"부모 설정...");
    AppendMenuW(m, MF_STRING, ID_MENU_LOCK, L"지금 잠금");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_MENU_ABOUT, L"정보");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(g_main);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_main, nullptr);
    PostMessageW(g_main, WM_NULL, 0, 0);
    DestroyMenu(m);
}

LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_taskbarCreated && msg != 0) {
        AddTray();
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        if (wp == TIMER_POLL) Poll();
        return 0;
    case WM_TRAY:
        if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) ShowTrayMenu();
        else if (lp == WM_LBUTTONUP && g_haveStatus && !g_st.locked)
            ShowToast(GT_PRODUCT_NAME, L"남은 시간: " + FormatDuration(g_st.remaining) + L"\n오늘 사용: " + FormatDuration(g_st.usedSec), 6000);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_MENU_SETTINGS: {
            std::wstring token;
            if (ParentAuth(nullptr, token)) RunSettingsDialog(nullptr, token);
            break;
        }
        case ID_MENU_LOCK:
            if (MessageBoxW(nullptr, L"지금 화면을 잠글까요?\n다시 사용하려면 부모 암호가 필요합니다.", GT_PRODUCT_NAME,
                            MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) == IDYES) {
                std::vector<std::wstring> r;
                PipeRequest({L"LOCKSELF"}, r);
                Poll();
            }
            break;
        case ID_MENU_ABOUT: {
            std::wstring t = GT_PRODUCT_NAME L" " GT_VERSION L"\n자녀 PC 사용시간 제어\n\n";
            if (*GT_PUBLISHER) t += std::wstring(GT_PUBLISHER) + L"\n";
            if (*GT_SUPPORT_TEXT) t += std::wstring(GT_SUPPORT_TEXT) + L"\n";
            t += L"QR 코드: Project Nayuki QR Code generator (MIT License)";
            Msg(nullptr, t);
            break;
        }
        }
        return 0;
    case WM_DISPLAYCHANGE:
        g_lock.Rebuild();
        return 0;
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int RunAgent() {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\GameTimerAgent");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    g_inst = GetModuleHandleW(nullptr);
    HDC screen = GetDC(nullptr);
    g_scale = GetDeviceCaps(screen, LOGPIXELSY) / 96.0;
    ReleaseDC(nullptr, screen);
    g_fontToastTitle = CreateFontW(-(int)(18 * g_scale), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");
    g_fontToast = CreateFontW(-(int)(15 * g_scale), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Malgun Gothic");

    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = g_inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(IDI_APP));

    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"GTAgent";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = LockWndProc;
    wc.lpszClassName = L"GTLock";
    RegisterClassExW(&wc);
    wc.lpszClassName = L"GTLockCover";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = ToastProc;
    wc.lpszClassName = L"GTToast";
    RegisterClassExW(&wc);

    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    g_main = CreateWindowExW(0, L"GTAgent", GT_PRODUCT_NAME, 0, 0, 0, 0, 0, nullptr, nullptr, g_inst, nullptr);
    g_toast = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"GTToast", L"", WS_POPUP, 0, 0, 10, 10,
                              nullptr, nullptr, g_inst, nullptr);
    AddTray();
    Poll();
    SetTimer(g_main, TIMER_POLL, 1000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        HWND lockWnd = GetAncestor(msg.hwnd, GA_ROOT);
        wchar_t cls[16] = {};
        if (lockWnd) GetClassNameW(lockWnd, cls, 16);
        if (lockWnd && wcscmp(cls, L"GTLock") == 0 && IsDialogMessageW(lockWnd, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_lock.Hide();
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    if (mutex) CloseHandle(mutex);
    return 0;
}

}  // namespace gt
