#include "ui.h"

#include <commctrl.h>

#include <algorithm>

#include "../third_party/qrcodegen/qrcodegen.h"
#include "branding.h"
#include "ipc.h"
#include "policy.h"
#include "resource.h"
#include "serialize.h"
#include "winutil.h"

namespace gt {

std::wstring CRLF(const std::wstring& s) {
    std::wstring out;
    for (wchar_t c : s) {
        if (c == L'\n') out += L"\r\n";
        else if (c != L'\r') out += c;
    }
    return out;
}

std::wstring GetDlgText(HWND dlg, int id) {
    HWND h = GetDlgItem(dlg, id);
    int n = GetWindowTextLengthW(h);
    std::wstring s(n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize(n);
    return s;
}

static void SecureClear(HWND dlg, int id) {
    SetDlgItemTextW(dlg, id, L"");
}

void Msg(HWND owner, const std::wstring& text, UINT icon) {
    MessageBoxW(owner, text.c_str(), GT_PRODUCT_NAME, MB_OK | MB_TOPMOST | icon);
}

std::wstring ReplyError(const std::vector<std::wstring>& reply) {
    if (reply.empty()) return L"사용시간 제어 서비스에 연결할 수 없습니다.\n프로그램이 올바르게 설치되었는지 확인하세요.";
    if (reply.size() >= 2) return reply[1];
    return L"알 수 없는 오류";
}

bool QueryStatus(bool lockShown, AgentStatus& s) {
    std::vector<std::wstring> r;
    if (!PipeRequest({L"STATUS", lockShown ? L"1" : L"0"}, r, 2000) || r.size() < 22 || r[0] != L"OK") return false;
    s.configured = r[1] == L"1";
    s.controlled = r[2] == L"1";
    s.locked = r[3] == L"1";
    s.reason = (int)ToInt(r[4]);
    s.remaining = ToInt(r[5], -1);
    s.limitSec = ToInt(r[6], -1);
    s.usedSec = ToInt(r[7]);
    s.useWindow = r[8] == L"1";
    s.winStart = r[9];
    s.winEnd = r[10];
    s.failed = (int)ToInt(r[11]);
    s.maxFailed = (int)ToInt(r[12], 5);
    s.forcedCountdown = ToInt(r[13], -1);
    s.totp = r[14] == L"1";
    s.warnings = ParseIntList(r[15]);
    s.lockMessage = r[16];
    s.noticeSeq = (int)ToInt(r[17]);
    s.noticeText = r[18];
    s.reasonText = r[19];
    s.overrideActive = r[20] == L"1";
    s.failureAction = (int)ToInt(r[21]);
    return true;
}

// ───────── 새 암호 ─────────

struct NewPwCtx {
    const wchar_t* info;
    std::wstring password;
};

static INT_PTR CALLBACK NewPwProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (NewPwCtx*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        ctx = (NewPwCtx*)lp;
        if (ctx->info) SetDlgItemTextW(dlg, IDC_INFO, ctx->info);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            std::wstring a = GetDlgText(dlg, IDC_PW1), b = GetDlgText(dlg, IDC_PW2);
            if (a.size() < 4) {
                SetDlgItemTextW(dlg, IDC_ERROR, L"암호는 4자 이상이어야 합니다.");
                return TRUE;
            }
            if (a != b) {
                SetDlgItemTextW(dlg, IDC_ERROR, L"암호 확인이 일치하지 않습니다.");
                SecureClear(dlg, IDC_PW2);
                return TRUE;
            }
            ctx->password = a;
            EndDialog(dlg, IDOK);
        } else if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
        }
        return TRUE;
    }
    return FALSE;
}

static bool AskNewPassword(HWND owner, const wchar_t* info, std::wstring& pw) {
    NewPwCtx ctx{info, L""};
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_NEWPW), owner, NewPwProc, (LPARAM)&ctx) != IDOK)
        return false;
    pw = ctx.password;
    return true;
}

bool ChangePasswordDialog(HWND owner, const std::wstring& token, const wchar_t* info) {
    std::wstring pw;
    while (AskNewPassword(owner, info, pw)) {
        std::vector<std::wstring> r;
        if (PipeRequest({L"SETPW", token, pw}, r) && r[0] == L"OK") {
            Msg(owner, L"부모 암호가 변경되었습니다.");
            return true;
        }
        Msg(owner, ReplyError(r), MB_ICONWARNING);
    }
    return false;
}

// ───────── 복구 코드 표시 ─────────

static INT_PTR CALLBACK ShowCodeProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    static HFONT big = nullptr;
    switch (msg) {
    case WM_INITDIALOG: {
        SetDlgItemTextW(dlg, IDC_CODE_TEXT, (const wchar_t*)lp);
        if (!big) big = CreateFontW(-22, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH,
                                    L"Consolas");
        SendDlgItemMessageW(dlg, IDC_CODE_TEXT, WM_SETFONT, (WPARAM)big, TRUE);
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_SAVED_CHECK:
            EnableWindow(GetDlgItem(dlg, IDOK), IsDlgButtonChecked(dlg, IDC_SAVED_CHECK) == BST_CHECKED);
            break;
        case IDC_COPY: {
            std::wstring code = GetDlgText(dlg, IDC_CODE_TEXT);
            if (OpenClipboard(dlg)) {
                EmptyClipboard();
                HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (code.size() + 1) * sizeof(wchar_t));
                if (h) {
                    memcpy(GlobalLock(h), code.c_str(), (code.size() + 1) * sizeof(wchar_t));
                    GlobalUnlock(h);
                    SetClipboardData(CF_UNICODETEXT, h);
                }
                CloseClipboard();
            }
            break;
        }
        case IDOK:
            if (IsDlgButtonChecked(dlg, IDC_SAVED_CHECK) == BST_CHECKED) EndDialog(dlg, IDOK);
            break;
        }
        return TRUE;
    case WM_CLOSE:
        return TRUE;  // 확인 체크 전에는 닫지 않음
    }
    return FALSE;
}

void ShowRecoveryCode(HWND owner, const std::wstring& code) {
    DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SHOWCODE), owner, ShowCodeProc, (LPARAM)code.c_str());
}

// ───────── 복구 ─────────

struct RecoveryCtx {
    std::wstring token;
};

static void UpdateRecoveryUi(HWND dlg) {
    bool code = IsDlgButtonChecked(dlg, IDC_RB_CODE) == BST_CHECKED;
    EnableWindow(GetDlgItem(dlg, IDC_CODE), code);
    EnableWindow(GetDlgItem(dlg, IDC_ADMIN_USER), !code);
    EnableWindow(GetDlgItem(dlg, IDC_ADMIN_PW), !code);
}

static INT_PTR CALLBACK RecoveryProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (RecoveryCtx*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        CheckRadioButton(dlg, IDC_RB_CODE, IDC_RB_ADMIN, IDC_RB_CODE);
        UpdateRecoveryUi(dlg);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_RB_CODE:
        case IDC_RB_ADMIN:
            UpdateRecoveryUi(dlg);
            break;
        case IDOK: {
            bool code = IsDlgButtonChecked(dlg, IDC_RB_CODE) == BST_CHECKED;
            std::vector<std::wstring> r;
            SetCursor(LoadCursor(nullptr, IDC_WAIT));
            if (code)
                PipeRequest({L"AUTH", L"RECOVERY", GetDlgText(dlg, IDC_CODE)}, r);
            else
                PipeRequest({L"AUTH", L"ADMIN", GetDlgText(dlg, IDC_ADMIN_USER), GetDlgText(dlg, IDC_ADMIN_PW)}, r);
            SecureClear(dlg, IDC_ADMIN_PW);
            if (!r.empty() && r[0] == L"OK" && r.size() >= 2) {
                ctx->token = r[1];
                EndDialog(dlg, IDOK);
            } else {
                std::wstring e = ReplyError(r);
                if (r.size() >= 3) e += L"\n남은 시도: " + r[2] + L"회";
                SetDlgItemTextW(dlg, IDC_ERROR, CRLF(e).c_str());
            }
            break;
        }
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

static bool RecoveryFlow(HWND owner, std::wstring& token) {
    RecoveryCtx ctx;
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_RECOVERY), owner, RecoveryProc, (LPARAM)&ctx) !=
        IDOK)
        return false;
    token = ctx.token;
    ChangePasswordDialog(owner, token, L"인증되었습니다. 새 부모 암호를 정하세요. (4자 이상)");
    return true;
}

// ───────── 부모 인증 ─────────

struct AuthCtx {
    const wchar_t* info;
    std::wstring token;
    bool forgot = false;
};

static INT_PTR CALLBACK AuthProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (AuthCtx*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        ctx = (AuthCtx*)lp;
        if (ctx->info) SetDlgItemTextW(dlg, IDC_INFO, ctx->info);
        SetForegroundWindow(dlg);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDOK: {
            std::vector<std::wstring> r;
            SetCursor(LoadCursor(nullptr, IDC_WAIT));
            PipeRequest({L"AUTH", L"PW", GetDlgText(dlg, IDC_PASSWORD)}, r);
            SecureClear(dlg, IDC_PASSWORD);
            if (!r.empty() && r[0] == L"OK" && r.size() >= 2) {
                ctx->token = r[1];
                EndDialog(dlg, IDOK);
            } else {
                std::wstring e = ReplyError(r);
                if (r.size() >= 3) e += L"\n남은 시도: " + r[2] + L"회";
                SetDlgItemTextW(dlg, IDC_ERROR, CRLF(e).c_str());
                SetFocus(GetDlgItem(dlg, IDC_PASSWORD));
            }
            break;
        }
        case IDC_FORGOT:
            ctx->forgot = true;
            EndDialog(dlg, IDC_FORGOT);
            break;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

bool ParentAuth(HWND owner, std::wstring& token, const wchar_t* info) {
    AuthCtx ctx{info, L""};
    INT_PTR r = DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_AUTH), owner, AuthProc, (LPARAM)&ctx);
    if (r == IDOK) {
        token = ctx.token;
        return true;
    }
    if (r == IDC_FORGOT) return RecoveryFlow(owner, token);
    return false;
}

bool FirstSetup(HWND owner, std::wstring& token) {
    std::wstring pw;
    while (AskNewPassword(owner,
                          L"처음 사용합니다. 부모 암호를 정하세요. (4자 이상)\n자녀가 추측할 수 없는 암호를 사용하세요.",
                          pw)) {
        std::vector<std::wstring> r;
        if (PipeRequest({L"SETUP", pw}, r) && r[0] == L"OK" && r.size() >= 3) {
            ShowRecoveryCode(owner, r[1]);
            token = r[2];
            return true;
        }
        Msg(owner, ReplyError(r), MB_ICONWARNING);
        if (!r.empty() && r.size() >= 2 && r[1].find(L"이미") != std::wstring::npos) return false;
    }
    return false;
}

// ───────── 계정 추가 ─────────

struct AddUserCtx {
    std::vector<std::pair<std::wstring, bool>> accounts;
    std::wstring chosen;
};

static INT_PTR CALLBACK AddUserProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (AddUserCtx*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        ctx = (AddUserCtx*)lp;
        for (auto& a : ctx->accounts) {
            std::wstring label = a.first + (a.second ? L"  (관리자 - 권장하지 않음)" : L"  (표준 사용자)");
            SendDlgItemMessageW(dlg, IDC_ACCOUNT_COMBO, CB_ADDSTRING, 0, (LPARAM)label.c_str());
        }
        SendDlgItemMessageW(dlg, IDC_ACCOUNT_COMBO, CB_SETCURSEL, 0, 0);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            int i = (int)SendDlgItemMessageW(dlg, IDC_ACCOUNT_COMBO, CB_GETCURSEL, 0, 0);
            if (i < 0 || i >= (int)ctx->accounts.size()) return TRUE;
            if (ctx->accounts[i].second &&
                MessageBoxW(dlg,
                            L"선택한 계정은 관리자 계정입니다.\n관리자 계정은 서비스를 중지하거나 프로그램을 삭제할 수 "
                            L"있어 제어를 우회할 수 있습니다.\n\n그래도 추가하시겠습니까?",
                            GT_PRODUCT_NAME, MB_YESNO | MB_ICONWARNING) != IDYES)
                return TRUE;
            ctx->chosen = ctx->accounts[i].first;
            EndDialog(dlg, IDOK);
        } else if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
        }
        return TRUE;
    }
    return FALSE;
}

// ───────── 모바일 연동 ─────────

struct MobileCtx {
    std::wstring token;
    std::wstring secret, uri;
    bool enabled = false;
    int otpExt = 30;
    uint8_t qr[qrcodegen_BUFFER_LEN_MAX];
    bool qrOk = false;
};

static void UpdateMobileState(HWND dlg, MobileCtx* ctx) {
    SetDlgItemTextW(dlg, IDC_MOBILE_STATE,
                    ctx->enabled ? L"현재 상태: 연동됨. 새로 연동을 완료하면 이전에 등록한 앱 코드는 더 이상 쓸 수 없습니다."
                                 : L"현재 상태: 연동되지 않음");
    EnableWindow(GetDlgItem(dlg, IDC_TOTP_OFF), ctx->enabled);
}

static INT_PTR CALLBACK MobileProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (MobileCtx*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG: {
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        ctx = (MobileCtx*)lp;
        std::wstring info =
            L"1. 부모님 스마트폰에 Google Authenticator 또는 Microsoft Authenticator 앱을 설치합니다.\r\n"
            L"2. 앱에서 아래 QR 코드를 스캔합니다.\r\n"
            L"3. 앱에 표시된 6자리 코드를 입력하고 [연동 완료]를 누릅니다.\r\n"
            L"연동 후 잠금 화면에서 자녀가 '모바일 인증코드'를 고르고 부모님이 알려 준 코드를 넣으면 " +
            std::to_wstring(ctx->otpExt) + L"분 연장됩니다. (인터넷 연결 불필요)";
        SetDlgItemTextW(dlg, IDC_INFO, info.c_str());
        std::vector<std::wstring> r;
        if (PipeRequest({L"TOTPBEGIN", ctx->token}, r) && r[0] == L"OK" && r.size() >= 3) {
            ctx->secret = r[1];
            ctx->uri = r[2];
            std::wstring grouped;
            for (size_t i = 0; i < ctx->secret.size(); i++) {
                if (i && i % 4 == 0) grouped += L' ';
                grouped += ctx->secret[i];
            }
            SetDlgItemTextW(dlg, IDC_SECRET, grouped.c_str());
            uint8_t temp[qrcodegen_BUFFER_LEN_MAX];
            ctx->qrOk = qrcodegen_encodeText(ToUtf8(ctx->uri).c_str(), temp, ctx->qr, qrcodegen_Ecc_MEDIUM,
                                             qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true);
        } else {
            SetDlgItemTextW(dlg, IDC_ERROR, ReplyError(r).c_str());
        }
        UpdateMobileState(dlg, ctx);
        return TRUE;
    }
    case WM_DRAWITEM: {
        auto* di = (DRAWITEMSTRUCT*)lp;
        if (di->CtlID != IDC_QR) break;
        FillRect(di->hDC, &di->rcItem, (HBRUSH)GetStockObject(WHITE_BRUSH));
        if (ctx && ctx->qrOk) {
            int n = qrcodegen_getSize(ctx->qr);
            int w = std::min(di->rcItem.right - di->rcItem.left, di->rcItem.bottom - di->rcItem.top);
            int cell = std::max(1, w / (n + 8));
            int off = (w - cell * n) / 2;
            HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                    if (qrcodegen_getModule(ctx->qr, x, y)) {
                        RECT rc{di->rcItem.left + off + x * cell, di->rcItem.top + off + y * cell,
                                di->rcItem.left + off + (x + 1) * cell, di->rcItem.top + off + (y + 1) * cell};
                        FillRect(di->hDC, &rc, black);
                    }
        }
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_CONFIRM: {
            std::vector<std::wstring> r;
            PipeRequest({L"TOTPCONFIRM", ctx->token, GetDlgText(dlg, IDC_OTP_CODE)}, r);
            if (!r.empty() && r[0] == L"OK") {
                ctx->enabled = true;
                Msg(dlg, L"모바일 연동이 완료되었습니다.\n앞으로 잠금 화면에서 부모님 앱의 6자리 코드로 사용 시간을 연장할 수 있습니다.");
                EndDialog(dlg, IDOK);
            } else {
                SetDlgItemTextW(dlg, IDC_ERROR, ReplyError(r).c_str());
            }
            break;
        }
        case IDC_TOTP_OFF: {
            if (MessageBoxW(dlg, L"모바일 연동을 해제할까요?", GT_PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) break;
            std::vector<std::wstring> r;
            if (PipeRequest({L"TOTPOFF", ctx->token}, r) && r[0] == L"OK") {
                ctx->enabled = false;
                UpdateMobileState(dlg, ctx);
            } else {
                Msg(dlg, ReplyError(r), MB_ICONWARNING);
            }
            break;
        }
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            break;
        }
        return TRUE;
    }
    return FALSE;
}

// ───────── 설정 ─────────

struct SettingsCtx {
    std::wstring token;
    GlobalConfig cfg;
    int current = -1;
};

static bool Call(HWND dlg, SettingsCtx* ctx, std::vector<std::wstring> req, std::vector<std::wstring>& r) {
    // req[1]은 토큰 자리
    for (int attempt = 0; attempt < 2; attempt++) {
        req[1] = ctx->token;
        if (PipeRequest(req, r) && !r.empty() && r[0] == L"OK") return true;
        if (attempt == 0 && r.size() >= 2 && r[1].find(L"인증이 만료") != std::wstring::npos) {
            if (!ParentAuth(dlg, ctx->token, L"인증 시간이 지났습니다. 부모 암호를 다시 입력하세요.")) return false;
            continue;
        }
        Msg(dlg, ReplyError(r), MB_ICONWARNING);
        return false;
    }
    return false;
}

static void SetTimePicker(HWND dlg, int id, int minutes) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    st.wHour = (WORD)(minutes / 60);
    st.wMinute = (WORD)(minutes % 60);
    st.wSecond = 0;
    st.wMilliseconds = 0;
    SendDlgItemMessageW(dlg, id, DTM_SETFORMATW, 0, (LPARAM)L"HH:mm");
    SendDlgItemMessageW(dlg, id, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&st);
}

static int GetTimePicker(HWND dlg, int id) {
    SYSTEMTIME st{};
    SendDlgItemMessageW(dlg, id, DTM_GETSYSTEMTIME, 0, (LPARAM)&st);
    return st.wHour * 60 + st.wMinute;
}

static void ShowUser(HWND dlg, SettingsCtx* ctx) {
    bool has = ctx->current >= 0 && ctx->current < (int)ctx->cfg.users.size();
    int ids[] = {IDC_ENABLED,   IDC_WEEKDAY,   IDC_WEEKEND,     IDC_USE_WINDOW, IDC_START,     IDC_END,
                 IDC_WARNINGS,  IDC_LOCKMSG,   IDC_APPLY,       IDC_DEL_USER,   IDC_RESET_TODAY, IDC_EXT_MIN,
                 IDC_EXTEND,    IDC_UNLIMITED, IDC_LOCKNOW,     IDC_CANCEL_EXT};
    for (int id : ids) EnableWindow(GetDlgItem(dlg, id), has);
    SendDlgItemMessageW(dlg, IDC_HISTORY, LB_RESETCONTENT, 0, 0);
    if (!has) {
        SetDlgItemTextW(dlg, IDC_TODAY, L"[계정 추가...]로 제어할 자녀 계정을 먼저 추가하세요.");
        return;
    }
    const ControlledUser& u = ctx->cfg.users[ctx->current];
    const UserPolicy& p = u.policy;
    CheckDlgButton(dlg, IDC_ENABLED, p.enabled ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemInt(dlg, IDC_WEEKDAY, p.weekdayLimitMin, FALSE);
    SetDlgItemInt(dlg, IDC_WEEKEND, p.weekendLimitMin, FALSE);
    CheckDlgButton(dlg, IDC_USE_WINDOW, p.useWindow ? BST_CHECKED : BST_UNCHECKED);
    SetTimePicker(dlg, IDC_START, p.windowStartMin);
    SetTimePicker(dlg, IDC_END, p.windowEndMin);
    SetDlgItemTextW(dlg, IDC_WARNINGS, JoinInts(p.warnings).c_str());
    SetDlgItemTextW(dlg, IDC_LOCKMSG, CRLF(p.lockMessage).c_str());

    LocalNow ln = GetLocalNow();
    Status st = Evaluate(p, u.state, ln);
    std::wstring today = L"오늘 사용: " + FormatDuration(u.state.usedSec) + L"\r\n";
    if (!p.enabled) today += L"상태: 제어 꺼짐";
    else if (st.locked) today += L"상태: 잠김 - " + ReasonText(st.reason, p, ln.weekday);
    else today += L"남은 시간: " + FormatDuration(st.remainingSec) + (st.overrideActive ? L" (연장 중)" : L"");
    if (u.state.forcedCount) today += L"\r\n암호 오류로 강제 종료: " + std::to_wstring(u.state.forcedCount) + L"회";
    SetDlgItemTextW(dlg, IDC_TODAY, today.c_str());
    int shown = 0;
    for (auto it = u.state.history.rbegin(); it != u.state.history.rend() && shown < 30; ++it, ++shown) {
        std::wstring line = it->first + L"   " + FormatDuration((int64_t)it->second * 60);
        SendDlgItemMessageW(dlg, IDC_HISTORY, LB_ADDSTRING, 0, (LPARAM)line.c_str());
    }
    if (!shown) SendDlgItemMessageW(dlg, IDC_HISTORY, LB_ADDSTRING, 0, (LPARAM)L"(지난 사용 기록 없음)");
}

static void Reload(HWND dlg, SettingsCtx* ctx, const std::wstring& select = L"") {
    std::vector<std::wstring> r;
    if (!Call(dlg, ctx, {L"GETCFG", L""}, r) || r.size() < 2) return;
    std::wstring prev = select;
    if (prev.empty() && ctx->current >= 0 && ctx->current < (int)ctx->cfg.users.size())
        prev = ctx->cfg.users[ctx->current].name;
    ParseConfig(r[1], ctx->cfg);
    SendDlgItemMessageW(dlg, IDC_USER_COMBO, CB_RESETCONTENT, 0, 0);
    ctx->current = ctx->cfg.users.empty() ? -1 : 0;
    for (size_t i = 0; i < ctx->cfg.users.size(); i++) {
        SendDlgItemMessageW(dlg, IDC_USER_COMBO, CB_ADDSTRING, 0, (LPARAM)ctx->cfg.users[i].name.c_str());
        if (_wcsicmp(ctx->cfg.users[i].name.c_str(), prev.c_str()) == 0) ctx->current = (int)i;
    }
    SendDlgItemMessageW(dlg, IDC_USER_COMBO, CB_SETCURSEL, ctx->current, 0);
    SendDlgItemMessageW(dlg, IDC_FAIL_ACTION, CB_SETCURSEL, (int)ctx->cfg.failureAction, 0);
    CheckDlgButton(dlg, IDC_BLOCK_TASKMGR, ctx->cfg.blockTaskMgr ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemInt(dlg, IDC_OTP_EXT, ctx->cfg.otpExtensionMin, FALSE);
    SetDlgItemTextW(dlg, IDC_MOBILE_STATE, ctx->cfg.totpSecret.empty() ? L"모바일: 연동 안 됨" : L"모바일: 연동됨");
    ShowUser(dlg, ctx);
}

static void Apply(HWND dlg, SettingsCtx* ctx) {
    if (ctx->current < 0) return;
    UserPolicy p = ctx->cfg.users[ctx->current].policy;
    p.enabled = IsDlgButtonChecked(dlg, IDC_ENABLED) == BST_CHECKED;
    BOOL ok1, ok2;
    p.weekdayLimitMin = (int)GetDlgItemInt(dlg, IDC_WEEKDAY, &ok1, FALSE);
    p.weekendLimitMin = (int)GetDlgItemInt(dlg, IDC_WEEKEND, &ok2, FALSE);
    if (!ok1 || !ok2 || p.weekdayLimitMin > 1440 || p.weekendLimitMin > 1440) {
        Msg(dlg, L"하루 사용 시간은 0~1440분 사이로 입력하세요.", MB_ICONWARNING);
        return;
    }
    p.useWindow = IsDlgButtonChecked(dlg, IDC_USE_WINDOW) == BST_CHECKED;
    p.windowStartMin = GetTimePicker(dlg, IDC_START);
    p.windowEndMin = GetTimePicker(dlg, IDC_END);
    if (p.useWindow && p.windowStartMin == p.windowEndMin) {
        Msg(dlg, L"시작 시각과 마감 시각이 같습니다. 시간대를 다시 지정하세요.", MB_ICONWARNING);
        return;
    }
    p.warnings = ParseIntList(GetDlgText(dlg, IDC_WARNINGS));
    p.lockMessage = GetDlgText(dlg, IDC_LOCKMSG);
    BOOL ok3;
    int otpExt = (int)GetDlgItemInt(dlg, IDC_OTP_EXT, &ok3, FALSE);
    if (!ok3 || otpExt < 5 || otpExt > 240) otpExt = 30;
    int fail = (int)SendDlgItemMessageW(dlg, IDC_FAIL_ACTION, CB_GETCURSEL, 0, 0);
    bool block = IsDlgButtonChecked(dlg, IDC_BLOCK_TASKMGR) == BST_CHECKED;

    std::wstring name = ctx->cfg.users[ctx->current].name;
    std::vector<std::wstring> r;
    if (!Call(dlg, ctx, {L"SETUSER", L"", name, SerializePolicy(p)}, r)) return;
    std::wstring summary = r.size() >= 2 ? r[1] : L"";
    std::vector<std::wstring> r2;
    Call(dlg, ctx,
         {L"SETGLOBAL", L"", std::to_wstring(otpExt), std::to_wstring(fail < 0 ? 0 : fail), block ? L"1" : L"0"}, r2);
    Reload(dlg, ctx, name);

    // 적용 결과 안내
    const ControlledUser& u = ctx->cfg.users[ctx->current];
    LocalNow ln = GetLocalNow();
    Status st = Evaluate(u.policy, u.state, ln);
    std::wstring msg = L"[" + name + L"] 사용시간 설정이 적용되었습니다.\n\n" + summary + L"\n\n";
    if (!u.policy.enabled) msg += L"이 계정은 현재 제어하지 않습니다.";
    else if (st.locked) msg += L"현재 상태: 사용 불가 (" + ReasonText(st.reason, u.policy, ln.weekday) + L")\n자녀 화면이 곧 잠깁니다.";
    else msg += L"오늘 남은 시간: " + FormatDuration(st.remainingSec);
    msg += L"\n\n자녀 화면에도 변경 알림이 표시됩니다.";
    Msg(dlg, msg);
}

static INT_PTR CALLBACK SettingsProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (SettingsCtx*)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG: {
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        ctx = (SettingsCtx*)lp;
        std::wstring caption = GT_PRODUCT_NAME L" " GT_VERSION L" - 부모 설정";
        SetWindowTextW(dlg, caption.c_str());
        HICON icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP));
        SendMessageW(dlg, WM_SETICON, ICON_BIG, (LPARAM)icon);
        SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)icon);
        SendDlgItemMessageW(dlg, IDC_FAIL_ACTION, CB_ADDSTRING, 0, (LPARAM)L"PC 종료");
        SendDlgItemMessageW(dlg, IDC_FAIL_ACTION, CB_ADDSTRING, 0, (LPARAM)L"로그오프");
        SetDlgItemInt(dlg, IDC_EXT_MIN, 30, FALSE);
        Reload(dlg, ctx);
        SetTimer(dlg, 1, 15000, nullptr);
        return TRUE;
    }
    case WM_TIMER:
        // 오늘 현황만 갱신 (편집 중인 값은 건드리지 않음)
        if (ctx && ctx->current >= 0) {
            std::vector<std::wstring> r;
            if (PipeRequest({L"GETCFG", ctx->token}, r) && r.size() >= 2 && r[0] == L"OK") {
                GlobalConfig fresh;
                if (ParseConfig(r[1], fresh) && ctx->current < (int)ctx->cfg.users.size()) {
                    if (ControlledUser* fu = fresh.FindUser(ctx->cfg.users[ctx->current].name)) {
                        ctx->cfg.users[ctx->current].state = fu->state;
                        LocalNow ln = GetLocalNow();
                        const ControlledUser& u = ctx->cfg.users[ctx->current];
                        Status st = Evaluate(u.policy, u.state, ln);
                        std::wstring today = L"오늘 사용: " + FormatDuration(u.state.usedSec) + L"\r\n" +
                                             (st.locked ? L"상태: 잠김" : L"남은 시간: " + FormatDuration(st.remainingSec));
                        SetDlgItemTextW(dlg, IDC_TODAY, today.c_str());
                    }
                }
            }
        }
        return TRUE;
    case WM_COMMAND: {
        std::vector<std::wstring> r;
        std::wstring name = (ctx && ctx->current >= 0) ? ctx->cfg.users[ctx->current].name : L"";
        switch (LOWORD(wp)) {
        case IDC_USER_COMBO:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                ctx->current = (int)SendDlgItemMessageW(dlg, IDC_USER_COMBO, CB_GETCURSEL, 0, 0);
                ShowUser(dlg, ctx);
            }
            break;
        case IDC_ADD_USER: {
            if (!Call(dlg, ctx, {L"LISTACCOUNTS", L""}, r)) break;
            AddUserCtx ac;
            for (size_t i = 1; i + 1 < r.size(); i += 2) {
                if (ctx->cfg.FindUser(r[i])) continue;
                ac.accounts.push_back({r[i], r[i + 1] == L"1"});
            }
            if (ac.accounts.empty()) {
                Msg(dlg, L"추가할 수 있는 계정이 없습니다.\nWindows 설정 > 계정 > 가족 및 다른 사용자에서 자녀용 표준 계정을 먼저 만드세요.");
                break;
            }
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_ADDUSER), dlg, AddUserProc, (LPARAM)&ac) !=
                IDOK)
                break;
            UserPolicy def;
            if (Call(dlg, ctx, {L"SETUSER", L"", ac.chosen, SerializePolicy(def)}, r)) {
                Reload(dlg, ctx, ac.chosen);
                Msg(dlg, L"[" + ac.chosen + L"] 계정을 추가했습니다.\n기본값(평일 2시간, 주말 3시간, 07:00~22:00)이 적용되었습니다.\n필요하면 값을 바꾸고 [적용]을 누르세요.");
            }
            break;
        }
        case IDC_DEL_USER:
            if (MessageBoxW(dlg, (L"[" + name + L"] 계정을 제어 대상에서 제외할까요?\n사용 기록도 함께 삭제됩니다.").c_str(),
                            GT_PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES &&
                Call(dlg, ctx, {L"DELUSER", L"", name}, r)) {
                ctx->current = -1;
                Reload(dlg, ctx);
            }
            break;
        case IDC_APPLY:
            Apply(dlg, ctx);
            break;
        case IDC_RESET_TODAY:
            if (MessageBoxW(dlg, L"오늘 사용한 시간을 0으로 되돌릴까요?", GT_PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES &&
                Call(dlg, ctx, {L"RESETTODAY", L"", name}, r))
                Reload(dlg, ctx);
            break;
        case IDC_EXTEND: {
            BOOL ok;
            int m = (int)GetDlgItemInt(dlg, IDC_EXT_MIN, &ok, FALSE);
            if (!ok || m <= 0 || m > 720) {
                Msg(dlg, L"연장 시간은 1~720분으로 입력하세요.", MB_ICONWARNING);
                break;
            }
            if (Call(dlg, ctx, {L"EXTEND", L"", name, std::to_wstring(m)}, r)) {
                Reload(dlg, ctx);
                Msg(dlg, L"[" + name + L"] 사용 시간을 " + FormatDuration((int64_t)m * 60) + L" 연장했습니다.");
            }
            break;
        }
        case IDC_CANCEL_EXT:
            if (Call(dlg, ctx, {L"EXTEND", L"", name, L"0"}, r)) {
                Reload(dlg, ctx);
                Msg(dlg, L"연장/제한 해제를 취소했습니다. 원래 설정이 적용됩니다.");
            }
            break;
        case IDC_UNLIMITED:
            if (Call(dlg, ctx, {L"EXTEND", L"", name, L"-1"}, r)) {
                Reload(dlg, ctx);
                Msg(dlg, L"[" + name + L"] 오늘 하루 사용 시간 제한을 해제했습니다.\n내일 0시에 자동으로 다시 적용됩니다.");
            }
            break;
        case IDC_LOCKNOW:
            if (MessageBoxW(dlg, (L"[" + name + L"] 화면을 지금 잠글까요?").c_str(), GT_PRODUCT_NAME,
                            MB_YESNO | MB_ICONQUESTION) == IDYES &&
                Call(dlg, ctx, {L"LOCKUSER", L"", name}, r))
                Reload(dlg, ctx);
            break;
        case IDC_CHANGE_PW:
            ChangePasswordDialog(dlg, ctx->token, L"새 부모 암호를 입력하세요. (4자 이상)");
            break;
        case IDC_NEW_RECOVERY:
            if (MessageBoxW(dlg, L"복구 코드를 새로 발급할까요?\n이전 복구 코드는 더 이상 쓸 수 없습니다.", GT_PRODUCT_NAME,
                            MB_YESNO | MB_ICONQUESTION) == IDYES &&
                Call(dlg, ctx, {L"NEWRECOVERY", L""}, r) && r.size() >= 2)
                ShowRecoveryCode(dlg, r[1]);
            break;
        case IDC_MOBILE: {
            MobileCtx* mc = new MobileCtx();
            mc->token = ctx->token;
            mc->enabled = !ctx->cfg.totpSecret.empty();
            mc->otpExt = ctx->cfg.otpExtensionMin;
            DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_MOBILE), dlg, MobileProc, (LPARAM)mc);
            delete mc;
            Reload(dlg, ctx);
            break;
        }
        case IDCANCEL:
            KillTimer(dlg, 1);
            EndDialog(dlg, IDCANCEL);
            break;
        }
        return TRUE;
    }
    }
    return FALSE;
}

void RunSettingsDialog(HWND owner, const std::wstring& token) {
    SettingsCtx ctx;
    ctx.token = token;
    DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner, SettingsProc, (LPARAM)&ctx);
}

int RunSettingsApp() {
    AgentStatus st;
    if (!QueryStatus(false, st)) {
        Msg(nullptr,
            L"사용시간 제어 서비스에 연결할 수 없습니다.\n\n프로그램이 설치되지 않았거나 서비스가 중지되어 있습니다.\n"
            L"관리자 권한으로 'GameTimer.exe /install'을 실행해 설치하세요.",
            MB_ICONWARNING);
        return 1;
    }
    std::wstring token;
    if (!st.configured) {
        if (!IsProcessElevatedAdmin()) {
            if (MessageBoxW(nullptr, L"처음 설정은 관리자(부모) 권한이 필요합니다.\n관리자 권한으로 다시 실행할까요?",
                            GT_PRODUCT_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES)
                RelaunchElevated(L"/settings");
            return 0;
        }
        if (!FirstSetup(nullptr, token)) return 0;
    } else if (!ParentAuth(nullptr, token)) {
        return 0;
    }
    RunSettingsDialog(nullptr, token);
    return 0;
}

}  // namespace gt
