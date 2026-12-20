#include "policy.h"

#include <algorithm>
#include <cwctype>

namespace gt {

ControlledUser* GlobalConfig::FindUser(const std::wstring& name) {
    for (auto& u : users) {
        if (u.name.size() != name.size()) continue;
        bool eq = true;
        for (size_t i = 0; i < name.size(); i++) {
            if (std::towlower(u.name[i]) != std::towlower(name[i])) { eq = false; break; }
        }
        if (eq) return &u;
    }
    return nullptr;
}

int TodayLimitMin(const UserPolicy& p, int weekday) {
    bool weekend = (weekday == 0 || weekday == 6);
    return weekend ? p.weekendLimitMin : p.weekdayLimitMin;
}

Status Evaluate(const UserPolicy& p, const UserState& s, const LocalNow& now) {
    Status st;
    if (!p.enabled) return st;

    if (s.manualLock) {
        st.locked = true;
        st.reason = LockReason::Manual;
        st.remainingSec = 0;
        return st;
    }

    if (s.overrideUntil > now.utc) {
        st.overrideActive = true;
        st.remainingSec = s.overrideUntil - now.utc;
        return st;
    }

    if (s.unlimitedToday) return st;

    int64_t remaining = -1;

    int limitMin = TodayLimitMin(p, now.weekday);
    if (limitMin > 0) {
        st.limitSec = (int64_t)limitMin * 60;
        int64_t rem = st.limitSec - s.usedSec;
        if (rem <= 0) {
            st.locked = true;
            st.reason = LockReason::DailyLimit;
            st.remainingSec = 0;
            return st;
        }
        remaining = rem;
    }

    if (p.useWindow && p.windowStartMin != p.windowEndMin) {
        int start = p.windowStartMin * 60;
        int end = p.windowEndMin * 60;
        int t = now.secOfDay;
        bool inside;
        int64_t untilEnd;
        if (start < end) {
            inside = (t >= start && t < end);
            untilEnd = end - t;
        } else {  // 자정을 넘기는 구간 (예: 20:00 ~ 01:00)
            inside = (t >= start || t < end);
            untilEnd = (t >= start) ? (86400 - t + end) : (end - t);
        }
        if (!inside) {
            st.locked = true;
            // 시작 전인지 마감 후인지: 다음 시작까지가 마감 이후보다 가까우면 '시작 전'
            if (start < end)
                st.reason = (t < start) ? LockReason::BeforeStart : LockReason::AfterEnd;
            else
                st.reason = LockReason::AfterEnd;
            st.remainingSec = 0;
            return st;
        }
        if (remaining < 0 || untilEnd < remaining) remaining = untilEnd;
    }

    st.remainingSec = remaining;
    return st;
}

bool Rollover(UserState& s, const std::wstring& today) {
    if (s.usageDate == today) return false;
    if (!s.usageDate.empty() && s.usedSec > 0) {
        s.history[s.usageDate] = (int)(s.usedSec / 60);
    }
    // 최근 90일만 보관 (yyyy-MM-dd는 사전순 = 날짜순)
    while (s.history.size() > 90) s.history.erase(s.history.begin());
    s.usageDate = today;
    s.usedSec = 0;
    s.unlimitedToday = false;
    return true;
}

int CrossedWarning(const std::vector<int>& warnings, int64_t prevRemaining, int64_t remaining) {
    if (prevRemaining < 0 || remaining < 0) return 0;
    int best = 0;
    for (int w : warnings) {
        if (w <= 0) continue;
        int64_t th = (int64_t)w * 60;
        if (prevRemaining > th && remaining <= th) {
            if (best == 0 || w < best) best = w;
        }
    }
    return best;
}

std::wstring FormatDuration(int64_t sec) {
    if (sec < 0) return L"제한 없음";
    if (sec < 60) return std::to_wstring(sec) + L"초";
    int64_t m = (sec + 59) / 60;  // 남은 시간은 올림 표시
    int64_t h = m / 60;
    m %= 60;
    if (h == 0) return std::to_wstring(m) + L"분";
    wchar_t buf[32];
    swprintf(buf, 32, L"%lld시간 %02lld분", (long long)h, (long long)m);
    return buf;
}

std::wstring FormatHHMM(int minutesOfDay) {
    wchar_t buf[8];
    swprintf(buf, 8, L"%02d:%02d", (minutesOfDay / 60) % 24, minutesOfDay % 60);
    return buf;
}

bool ParseHHMM(const std::wstring& text, int& minutesOfDay) {
    size_t colon = text.find(L':');
    if (colon == std::wstring::npos || colon == 0 || colon + 1 >= text.size()) return false;
    auto num = [](const std::wstring& t, int& out) {
        if (t.empty() || t.size() > 2) return false;
        out = 0;
        for (wchar_t c : t) {
            if (c < L'0' || c > L'9') return false;
            out = out * 10 + (c - L'0');
        }
        return true;
    };
    int h = 0, m = 0;
    if (!num(text.substr(0, colon), h) || !num(text.substr(colon + 1), m)) return false;
    if (h < 0 || h > 23 || m < 0 || m > 59) return false;
    minutesOfDay = h * 60 + m;
    return true;
}

std::wstring ReasonText(LockReason r, const UserPolicy& p, int weekday) {
    switch (r) {
    case LockReason::DailyLimit:
        return L"오늘 사용 가능 시간(" + FormatDuration((int64_t)TodayLimitMin(p, weekday) * 60) + L")을 모두 사용했습니다.";
    case LockReason::BeforeStart:
        return L"아직 사용 가능 시간이 아닙니다. (" + FormatHHMM(p.windowStartMin) + L" ~ " + FormatHHMM(p.windowEndMin) + L")";
    case LockReason::AfterEnd:
        return L"마감 시각이 지났습니다. (사용 가능: " + FormatHHMM(p.windowStartMin) + L" ~ " + FormatHHMM(p.windowEndMin) + L")";
    case LockReason::Manual:
        return L"컴퓨터가 잠겨 있습니다.";
    default:
        return L"";
    }
}

}  // namespace gt
