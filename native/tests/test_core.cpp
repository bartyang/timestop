// 정책/직렬화 단위 테스트 (Linux g++에서 실행: make test)
#include <cstdio>
#include <cstdlib>

#include "../src/policy.h"
#include "../src/serialize.h"

using namespace gt;

static int g_fail = 0, g_pass = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (cond) {                                                     \
            g_pass++;                                                   \
        } else {                                                        \
            g_fail++;                                                   \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                               \
    } while (0)

static LocalNow At(int weekday, int h, int m, long long utc = 1000000) {
    LocalNow n;
    n.date = L"2026-12-21";
    n.weekday = weekday;
    n.secOfDay = h * 3600 + m * 60;
    n.utc = utc;
    return n;
}

static void TestDailyLimit() {
    UserPolicy p;
    p.useWindow = false;
    p.weekdayLimitMin = 120;
    p.weekendLimitMin = 180;
    UserState s;
    s.usedSec = 0;
    Status st = Evaluate(p, s, At(1, 10, 0));
    CHECK(!st.locked);
    CHECK(st.remainingSec == 7200);
    CHECK(st.limitSec == 7200);

    s.usedSec = 7199;
    st = Evaluate(p, s, At(1, 10, 0));
    CHECK(!st.locked && st.remainingSec == 1);

    s.usedSec = 7200;
    st = Evaluate(p, s, At(1, 10, 0));
    CHECK(st.locked && st.reason == LockReason::DailyLimit);

    // 주말(토=6, 일=0)은 주말 한도
    st = Evaluate(p, s, At(6, 10, 0));
    CHECK(!st.locked && st.remainingSec == 3600);
    st = Evaluate(p, s, At(0, 10, 0));
    CHECK(!st.locked && st.remainingSec == 3600);

    // 0 = 제한 없음
    p.weekdayLimitMin = 0;
    st = Evaluate(p, s, At(2, 10, 0));
    CHECK(!st.locked && st.remainingSec == -1);
}

static void TestWindow() {
    UserPolicy p;
    p.weekdayLimitMin = 0;
    p.weekendLimitMin = 0;
    p.useWindow = true;
    p.windowStartMin = 7 * 60;
    p.windowEndMin = 22 * 60;
    UserState s;

    Status st = Evaluate(p, s, At(1, 6, 59));
    CHECK(st.locked && st.reason == LockReason::BeforeStart);
    st = Evaluate(p, s, At(1, 7, 0));
    CHECK(!st.locked && st.remainingSec == 15 * 3600);
    st = Evaluate(p, s, At(1, 21, 50));
    CHECK(!st.locked && st.remainingSec == 600);
    st = Evaluate(p, s, At(1, 22, 0));
    CHECK(st.locked && st.reason == LockReason::AfterEnd);

    // 자정을 넘기는 구간 20:00 ~ 01:00
    p.windowStartMin = 20 * 60;
    p.windowEndMin = 1 * 60;
    st = Evaluate(p, s, At(1, 19, 0));
    CHECK(st.locked);
    st = Evaluate(p, s, At(1, 23, 0));
    CHECK(!st.locked && st.remainingSec == 2 * 3600);
    st = Evaluate(p, s, At(1, 0, 30));
    CHECK(!st.locked && st.remainingSec == 1800);
    st = Evaluate(p, s, At(1, 1, 0));
    CHECK(st.locked);
}

static void TestCombined() {
    // 남은 한도(30분)와 마감까지(10분) 중 작은 값
    UserPolicy p;
    p.weekdayLimitMin = 60;
    p.windowStartMin = 7 * 60;
    p.windowEndMin = 22 * 60;
    UserState s;
    s.usedSec = 30 * 60;
    Status st = Evaluate(p, s, At(1, 21, 50));
    CHECK(!st.locked && st.remainingSec == 600);
    st = Evaluate(p, s, At(1, 12, 0));
    CHECK(!st.locked && st.remainingSec == 1800);
}

static void TestOverrides() {
    UserPolicy p;
    p.weekdayLimitMin = 60;
    UserState s;
    s.usedSec = 3600;
    LocalNow now = At(1, 23, 0, 5000);  // 한도 소진 + 마감 이후

    Status st = Evaluate(p, s, now);
    CHECK(st.locked);

    // 부모 연장: 한도와 시간대를 모두 무시
    s.overrideUntil = 5000 + 1800;
    st = Evaluate(p, s, now);
    CHECK(!st.locked && st.overrideActive && st.remainingSec == 1800);

    // 연장 만료
    s.overrideUntil = 5000;
    st = Evaluate(p, s, now);
    CHECK(st.locked);

    // 오늘 제한 해제
    s.unlimitedToday = true;
    st = Evaluate(p, s, now);
    CHECK(!st.locked && st.remainingSec == -1);

    // 지금 잠금은 연장/해제보다 우선
    s.manualLock = true;
    s.overrideUntil = 9999;
    st = Evaluate(p, s, now);
    CHECK(st.locked && st.reason == LockReason::Manual);

    // 제어 꺼짐
    p.enabled = false;
    st = Evaluate(p, s, now);
    CHECK(!st.locked);
}

static void TestRollover() {
    UserState s;
    s.usageDate = L"2026-12-20";
    s.usedSec = 95 * 60 + 30;
    s.unlimitedToday = true;
    CHECK(!Rollover(s, L"2026-12-20"));
    CHECK(Rollover(s, L"2026-12-21"));
    CHECK(s.usedSec == 0 && !s.unlimitedToday && s.usageDate == L"2026-12-21");
    CHECK(s.history[L"2026-12-20"] == 95);

    // 90일 초과분은 오래된 것부터 삭제
    for (int i = 0; i < 120; i++) {
        wchar_t d[16];
        swprintf(d, 16, L"2026-%02d-%02d", 1 + i / 28, 1 + i % 28);
        s.history[d] = i;
    }
    s.usedSec = 60;
    Rollover(s, L"2026-12-22");
    CHECK(s.history.size() == 90);
    CHECK(s.history.count(L"2026-01-01") == 0);
    CHECK(s.history.count(L"2026-12-21") == 1);
}

static void TestWarnings() {
    std::vector<int> w{10, 5, 1};
    CHECK(CrossedWarning(w, 601, 600) == 10);
    CHECK(CrossedWarning(w, 600, 599) == 0);
    CHECK(CrossedWarning(w, 301, 300) == 5);
    CHECK(CrossedWarning(w, 61, 60) == 1);
    CHECK(CrossedWarning(w, 700, 50) == 1);  // 한 번에 여러 지점을 지나면 가장 임박한 것
    CHECK(CrossedWarning(w, -1, 50) == 0);   // 첫 측정
    CHECK(CrossedWarning(w, 700, -1) == 0);  // 제한 없음
}

static void TestFormat() {
    CHECK(FormatDuration(-1) == L"제한 없음");
    CHECK(FormatDuration(30) == L"30초");
    CHECK(FormatDuration(60) == L"1분");
    CHECK(FormatDuration(61) == L"2분");
    CHECK(FormatDuration(3600) == L"1시간 00분");
    CHECK(FormatDuration(5 * 3600 + 5 * 60) == L"5시간 05분");
    int m = 0;
    CHECK(ParseHHMM(L"07:30", m) && m == 450);
    CHECK(ParseHHMM(L"23:59", m) && m == 1439);
    CHECK(!ParseHHMM(L"24:00", m));
    CHECK(!ParseHHMM(L"ab:cd", m));
    CHECK(!ParseHHMM(L"0730", m));
    CHECK(FormatHHMM(450) == L"07:30");
}

static void TestSerialize() {
    CHECK(Unescape(Escape(L"a\\b\nc\td")) == L"a\\b\nc\td");
    auto f = SplitFields(JoinFields({L"AUTH", L"PW", L"p\tw\\x\ny", L""}));
    CHECK(f.size() == 4 && f[2] == L"p\tw\\x\ny" && f[3].empty());

    GlobalConfig c;
    c.passwordHash = L"pbkdf2-sha256$1$aa$bb";
    c.recoveryHash = L"pbkdf2-sha256$1$cc$dd";
    c.totpSecret = L"JBSWY3DPEHPK3PXP";
    c.totpLastStep = 123456;
    c.otpExtensionMin = 45;
    c.failureAction = FailureAction::LogOff;
    c.blockTaskMgr = false;
    ControlledUser u;
    u.name = L"민수";
    u.policy.weekdayLimitMin = 90;
    u.policy.weekendLimitMin = 150;
    u.policy.windowStartMin = 9 * 60 + 30;
    u.policy.windowEndMin = 21 * 60;
    u.policy.warnings = {15, 3};
    u.policy.lockMessage = L"숙제부터!\n그다음 게임";
    u.state.usageDate = L"2026-12-20";
    u.state.usedSec = 4321;
    u.state.overrideUntil = 1767000000;
    u.state.manualLock = true;
    u.state.failedAttempts = 2;
    u.state.forcedCount = 1;
    u.state.history[L"2026-12-19"] = 88;
    u.state.history[L"2026-12-18"] = 120;
    c.users.push_back(u);
    ControlledUser u2;
    u2.name = L"Jiwoo";
    c.users.push_back(u2);

    GlobalConfig r;
    CHECK(ParseConfig(SerializeConfig(c, true), r));
    CHECK(r.passwordHash == c.passwordHash && r.recoveryHash == c.recoveryHash && r.totpSecret == c.totpSecret);
    CHECK(r.totpLastStep == 123456 && r.otpExtensionMin == 45);
    CHECK(r.failureAction == FailureAction::LogOff && !r.blockTaskMgr);
    CHECK(r.users.size() == 2);
    ControlledUser* ru = r.FindUser(L"민수");
    CHECK(ru != nullptr);
    if (ru) {
        CHECK(ru->policy.weekdayLimitMin == 90 && ru->policy.weekendLimitMin == 150);
        CHECK(ru->policy.windowStartMin == 570 && ru->policy.windowEndMin == 1260);
        CHECK(ru->policy.warnings.size() == 2 && ru->policy.warnings[0] == 15);
        CHECK(ru->policy.lockMessage == L"숙제부터!\n그다음 게임");
        CHECK(ru->state.usedSec == 4321 && ru->state.overrideUntil == 1767000000);
        CHECK(ru->state.manualLock && ru->state.failedAttempts == 2 && ru->state.forcedCount == 1);
        CHECK(ru->state.history.size() == 2 && ru->state.history[L"2026-12-18"] == 120);
    }
    CHECK(r.FindUser(L"jiwoo") != nullptr);  // 대소문자 무시

    // 설정 화면으로 보낼 때는 비밀 정보 제외
    std::wstring pub = SerializeConfig(c, false);
    CHECK(pub.find(L"pbkdf2") == std::wstring::npos);
    CHECK(pub.find(L"JBSWY3DPEHPK3PXP") == std::wstring::npos);
    GlobalConfig rp;
    CHECK(ParseConfig(pub, rp) && !rp.totpSecret.empty() && rp.passwordHash.empty());

    // 잘못된 값은 범위로 보정
    GlobalConfig bad;
    CHECK(ParseConfig(L"[global]\nmax_failed=99\notp_extension=1\n[user:x]\nweekday_limit=99999\nwindow_start=99:99\n", bad));
    CHECK(bad.maxFailed == 10 && bad.otpExtensionMin == 5);
    CHECK(bad.users[0].policy.weekdayLimitMin == 1440 && bad.users[0].policy.windowStartMin == 7 * 60);
    GlobalConfig none;
    CHECK(!ParseConfig(L"garbage", none));

    CHECK(ParseIntList(L"10, 5,1,5,x,0,-3") == (std::vector<int>{10, 5, 1}));
    CHECK(ToInt(L"-42") == -42 && ToInt(L"abc", 7) == 7 && ToInt(L"") == 0);
}

int main() {
    TestDailyLimit();
    TestWindow();
    TestCombined();
    TestOverrides();
    TestRollover();
    TestWarnings();
    TestFormat();
    TestSerialize();
    std::printf("core tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
