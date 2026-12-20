// 사용시간 정책 계산 (Windows API 비의존 - Linux에서도 단위 테스트 가능)
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace gt {

enum class FailureAction { Shutdown = 0, LogOff = 1 };

enum class LockReason {
    None = 0,
    DailyLimit = 1,   // 하루 사용 시간 소진
    BeforeStart = 2,  // 사용 가능 시작 시각 전
    AfterEnd = 3,     // 마감 시각 이후
    Manual = 4,       // 부모/본인이 '지금 잠금'
};

// 자녀 계정별 정책
struct UserPolicy {
    bool enabled = true;
    int weekdayLimitMin = 120;        // 0 = 제한 없음
    int weekendLimitMin = 180;        // 0 = 제한 없음
    bool useWindow = true;            // 사용 가능 시간대 적용
    int windowStartMin = 7 * 60;      // 07:00
    int windowEndMin = 22 * 60;       // 22:00 (시작보다 작으면 자정을 넘김)
    std::vector<int> warnings{10, 5, 1};  // 마감 전 알림(분)
    std::wstring lockMessage = L"오늘 컴퓨터 사용 시간이 끝났습니다.\n부모님께 말씀드리세요.";
};

// 자녀 계정별 상태 (서비스가 관리)
struct UserState {
    std::wstring usageDate;           // yyyy-MM-dd
    int64_t usedSec = 0;              // 오늘 사용한 시간(초)
    int64_t overrideUntil = 0;        // 부모가 허락한 연장 종료 시각 (Unix UTC 초)
    bool unlimitedToday = false;      // 오늘 제한 해제
    bool manualLock = false;          // 지금 잠금
    int failedAttempts = 0;           // 연속 암호 오류 (재부팅해도 유지)
    int forcedCount = 0;              // 5회 오류로 강제 종료된 누적 횟수
    std::map<std::wstring, int> history;  // 날짜 -> 사용 분 (최근 90일)
};

struct ControlledUser {
    std::wstring name;                // Windows 계정 이름
    UserPolicy policy;
    UserState state;
};

// 전체 설정 (서비스만 읽고 쓰는 파일에 저장)
struct GlobalConfig {
    std::wstring passwordHash;        // 부모 암호 PBKDF2
    std::wstring recoveryHash;        // 복구 코드 PBKDF2
    std::wstring totpSecret;          // Base32, 빈 값 = 모바일 미연동
    int64_t totpLastStep = 0;         // OTP 재사용 방지
    int otpExtensionMin = 30;         // OTP 1회 연장 시간
    int maxFailed = 5;                // 허용 오류 횟수
    FailureAction failureAction = FailureAction::Shutdown;
    bool blockTaskMgr = true;         // 자녀 계정의 작업 관리자 차단
    std::vector<ControlledUser> users;

    ControlledUser* FindUser(const std::wstring& name);
    bool IsConfigured() const { return !passwordHash.empty(); }
};

struct LocalNow {
    std::wstring date;   // yyyy-MM-dd
    int weekday = 0;     // 0=일 .. 6=토
    int secOfDay = 0;    // 0..86399
    int64_t utc = 0;     // Unix 초
};

struct Status {
    bool locked = false;
    LockReason reason = LockReason::None;
    int64_t remainingSec = -1;   // -1 = 제한 없음
    int64_t limitSec = -1;       // 오늘 허용량(초), -1 = 제한 없음
    bool overrideActive = false;
};

int TodayLimitMin(const UserPolicy& p, int weekday);
Status Evaluate(const UserPolicy& p, const UserState& s, const LocalNow& now);

// 날짜가 바뀌면 사용량을 기록으로 옮기고 초기화한다. 바뀌었으면 true.
bool Rollover(UserState& s, const std::wstring& today);

// 남은 시간이 알림 시점을 지나갔는지 (prev > w*60 >= cur). 지나간 알림(분) 중 가장 작은 값, 없으면 0.
int CrossedWarning(const std::vector<int>& warnings, int64_t prevRemaining, int64_t remaining);

// 표시용
std::wstring FormatDuration(int64_t sec);       // "1시간 05분", "45분", "30초"
std::wstring FormatHHMM(int minutesOfDay);      // "07:00"
bool ParseHHMM(const std::wstring& text, int& minutesOfDay);
std::wstring ReasonText(LockReason r, const UserPolicy& p, int weekday);

}  // namespace gt
