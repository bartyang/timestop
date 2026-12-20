#include "serialize.h"

#include <algorithm>

namespace gt {

std::wstring Escape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        switch (c) {
        case L'\\': out += L"\\\\"; break;
        case L'\n': out += L"\\n"; break;
        case L'\r': break;  // CR은 버린다 (표시할 때 CRLF로 복원)
        case L'\t': out += L"\\t"; break;
        default: out += c;
        }
    }
    return out;
}

std::wstring Unescape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == L'\\' && i + 1 < s.size()) {
            wchar_t n = s[++i];
            if (n == L'n') out += L'\n';
            else if (n == L't') out += L'\t';
            else out += n;
        } else {
            out += s[i];
        }
    }
    return out;
}

std::wstring JoinFields(const std::vector<std::wstring>& fields) {
    std::wstring out;
    for (size_t i = 0; i < fields.size(); i++) {
        if (i) out += L'\t';
        out += Escape(fields[i]);
    }
    return out;
}

std::vector<std::wstring> SplitFields(const std::wstring& msg) {
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t c : msg) {
        if (c == L'\t') {
            out.push_back(Unescape(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(Unescape(cur));
    return out;
}

long long ToInt(const std::wstring& s, long long def) {
    size_t i = 0;
    while (i < s.size() && s[i] == L' ') i++;
    bool neg = false;
    if (i < s.size() && (s[i] == L'-' || s[i] == L'+')) neg = (s[i++] == L'-');
    if (i >= s.size() || s[i] < L'0' || s[i] > L'9') return def;
    long long v = 0;
    for (; i < s.size() && s[i] >= L'0' && s[i] <= L'9'; i++) {
        if (v > 922337203685477580LL) return def;  // 오버플로 방지
        v = v * 10 + (s[i] - L'0');
    }
    return neg ? -v : v;
}

std::wstring JoinInts(const std::vector<int>& v) {
    std::wstring out;
    for (size_t i = 0; i < v.size(); i++) {
        if (i) out += L',';
        out += std::to_wstring(v[i]);
    }
    return out;
}

std::vector<int> ParseIntList(const std::wstring& s) {
    std::vector<int> out;
    std::wstring cur;
    bool neg = false;
    auto flush = [&]() {
        if (!cur.empty()) {
            long long v = ToInt(cur, -1);
            if (!neg && v > 0 && v <= 600 && std::find(out.begin(), out.end(), (int)v) == out.end()) out.push_back((int)v);
            cur.clear();
        }
        neg = false;
    };
    for (wchar_t c : s) {
        if (c >= L'0' && c <= L'9') {
            cur += c;
        } else {
            flush();
            neg = (c == L'-');  // 음수는 무시
        }
    }
    flush();
    std::sort(out.rbegin(), out.rend());
    return out;
}

static void WritePolicy(std::wstring& o, const UserPolicy& p) {
    o += L"enabled=" + std::to_wstring((p.enabled ? 1 : 0)) + L"\n";
    o += L"weekday_limit=" + std::to_wstring(p.weekdayLimitMin) + L"\n";
    o += L"weekend_limit=" + std::to_wstring(p.weekendLimitMin) + L"\n";
    o += L"use_window=" + std::to_wstring((p.useWindow ? 1 : 0)) + L"\n";
    o += L"window_start=" + FormatHHMM(p.windowStartMin) + L"\n";
    o += L"window_end=" + FormatHHMM(p.windowEndMin) + L"\n";
    o += L"warnings=" + JoinInts(p.warnings) + L"\n";
    o += L"lock_message=" + Escape(p.lockMessage) + L"\n";
}

static bool ApplyPolicyKey(UserPolicy& p, const std::wstring& k, const std::wstring& v) {
    if (k == L"enabled") p.enabled = ToInt(v) != 0;
    else if (k == L"weekday_limit") p.weekdayLimitMin = (int)std::clamp<long long>(ToInt(v), 0, 24 * 60);
    else if (k == L"weekend_limit") p.weekendLimitMin = (int)std::clamp<long long>(ToInt(v), 0, 24 * 60);
    else if (k == L"use_window") p.useWindow = ToInt(v) != 0;
    else if (k == L"window_start") ParseHHMM(v, p.windowStartMin);
    else if (k == L"window_end") ParseHHMM(v, p.windowEndMin);
    else if (k == L"warnings") p.warnings = ParseIntList(v);
    else if (k == L"lock_message") p.lockMessage = Unescape(v);
    else return false;
    return true;
}

std::wstring SerializePolicy(const UserPolicy& p) {
    std::wstring o;
    WritePolicy(o, p);
    return o;
}

static std::vector<std::wstring> Lines(const std::wstring& text) {
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t c : text) {
        if (c == L'\n') { out.push_back(cur); cur.clear(); }
        else if (c != L'\r') cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

static bool SplitKV(const std::wstring& line, std::wstring& k, std::wstring& v) {
    size_t eq = line.find(L'=');
    if (eq == std::wstring::npos) return false;
    k = line.substr(0, eq);
    v = line.substr(eq + 1);
    return true;
}

bool ParsePolicy(const std::wstring& text, UserPolicy& p) {
    for (auto& line : Lines(text)) {
        std::wstring k, v;
        if (SplitKV(line, k, v)) ApplyPolicyKey(p, k, v);
    }
    return true;
}

std::wstring SerializeConfig(const GlobalConfig& c, bool includeSecrets) {
    std::wstring o;
    o += L"[global]\n";
    o += L"version=2\n";
    if (includeSecrets) {
        o += L"password_hash=" + c.passwordHash + L"\n";
        o += L"recovery_hash=" + c.recoveryHash + L"\n";
        o += L"totp_secret=" + c.totpSecret + L"\n";
    } else {
        o += L"totp_enabled=" + std::to_wstring((c.totpSecret.empty() ? 0 : 1)) + L"\n";
    }
    o += L"totp_last_step=" + std::to_wstring(c.totpLastStep) + L"\n";
    o += L"otp_extension=" + std::to_wstring(c.otpExtensionMin) + L"\n";
    o += L"max_failed=" + std::to_wstring(c.maxFailed) + L"\n";
    o += L"failure_action=" + std::to_wstring((int)c.failureAction) + L"\n";
    o += L"block_taskmgr=" + std::to_wstring((c.blockTaskMgr ? 1 : 0)) + L"\n";
    for (auto& u : c.users) {
        o += L"\n[user:" + Escape(u.name) + L"]\n";
        WritePolicy(o, u.policy);
        const UserState& s = u.state;
        o += L"usage_date=" + s.usageDate + L"\n";
        o += L"used_sec=" + std::to_wstring(s.usedSec) + L"\n";
        o += L"override_until=" + std::to_wstring(s.overrideUntil) + L"\n";
        o += L"unlimited_today=" + std::to_wstring((s.unlimitedToday ? 1 : 0)) + L"\n";
        o += L"manual_lock=" + std::to_wstring((s.manualLock ? 1 : 0)) + L"\n";
        o += L"failed_attempts=" + std::to_wstring(s.failedAttempts) + L"\n";
        o += L"forced_count=" + std::to_wstring(s.forcedCount) + L"\n";
        o += L"history=";
        bool first = true;
        for (auto& kv : s.history) {
            if (!first) o += L",";
            o += kv.first + L":" + std::to_wstring(kv.second);
            first = false;
        }
        o += L"\n";
    }
    return o;
}

bool ParseConfig(const std::wstring& text, GlobalConfig& c) {
    c = GlobalConfig();
    ControlledUser* cur = nullptr;
    bool inGlobal = false;
    bool sawGlobal = false;
    for (auto& line : Lines(text)) {
        if (line.empty() || line[0] == L'#' || line[0] == L';') continue;
        if (line[0] == L'[') {
            size_t close = line.rfind(L']');
            if (close == std::wstring::npos) return false;
            std::wstring sec = line.substr(1, close - 1);
            if (sec == L"global") {
                inGlobal = true;
                sawGlobal = true;
                cur = nullptr;
            } else if (sec.rfind(L"user:", 0) == 0) {
                inGlobal = false;
                ControlledUser u;
                u.name = Unescape(sec.substr(5));
                c.users.push_back(u);
                cur = &c.users.back();
            } else {
                inGlobal = false;
                cur = nullptr;
            }
            continue;
        }
        std::wstring k, v;
        if (!SplitKV(line, k, v)) continue;
        if (inGlobal) {
            if (k == L"password_hash") c.passwordHash = v;
            else if (k == L"recovery_hash") c.recoveryHash = v;
            else if (k == L"totp_secret") c.totpSecret = v;
            else if (k == L"totp_enabled") { if (ToInt(v)) c.totpSecret = L"(set)"; }
            else if (k == L"totp_last_step") c.totpLastStep = ToInt(v);
            else if (k == L"otp_extension") c.otpExtensionMin = (int)std::clamp<long long>(ToInt(v, 30), 5, 240);
            else if (k == L"max_failed") c.maxFailed = (int)std::clamp<long long>(ToInt(v, 5), 3, 10);
            else if (k == L"failure_action") c.failureAction = ToInt(v) == 1 ? FailureAction::LogOff : FailureAction::Shutdown;
            else if (k == L"block_taskmgr") c.blockTaskMgr = ToInt(v) != 0;
        } else if (cur) {
            if (ApplyPolicyKey(cur->policy, k, v)) continue;
            UserState& s = cur->state;
            if (k == L"usage_date") s.usageDate = v;
            else if (k == L"used_sec") s.usedSec = std::max<long long>(0, ToInt(v));
            else if (k == L"override_until") s.overrideUntil = ToInt(v);
            else if (k == L"unlimited_today") s.unlimitedToday = ToInt(v) != 0;
            else if (k == L"manual_lock") s.manualLock = ToInt(v) != 0;
            else if (k == L"failed_attempts") s.failedAttempts = (int)ToInt(v);
            else if (k == L"forced_count") s.forcedCount = (int)ToInt(v);
            else if (k == L"history") {
                std::wstring item;
                auto flush = [&]() {
                    size_t colon = item.find(L':');
                    if (colon != std::wstring::npos) s.history[item.substr(0, colon)] = (int)ToInt(item.substr(colon + 1));
                    item.clear();
                };
                for (wchar_t ch : v) {
                    if (ch == L',') flush();
                    else item += ch;
                }
                flush();
            }
        }
    }
    return sawGlobal;
}

}  // namespace gt
