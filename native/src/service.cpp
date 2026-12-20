// SYSTEM 권한으로 동작하는 제어 서비스.
//  - 설정/사용량/암호 해시를 보관 (자녀 계정은 파일을 읽을 수도 없음)
//  - 자녀 세션의 사용 시간 집계, 정책 판정
//  - 자녀 세션에 잠금화면 에이전트(/agent)를 띄우고, 꺼지면 다시 띄움
//  - 잠금이 필요한데 잠금화면이 떠 있지 않으면 해당 세션을 로그오프 (우회 차단)
//  - 암호 5회 오류 시 PC 강제 종료/로그오프
#include <windows.h>
#include <sddl.h>
#include <userenv.h>
#include <wtsapi32.h>

#include <algorithm>
#include <map>
#include <set>

#include "branding.h"
#include "crypto.h"
#include "serialize.h"
#include "winutil.h"

namespace gt {

namespace {

const ULONGLONG kTokenLifetimeMs = 10 * 60 * 1000;
const ULONGLONG kForcedDelayMs = 10 * 1000;       // 5회 오류 후 강제 종료까지 (안내 표시 시간)
const ULONGLONG kLockGraceMs = 20 * 1000;         // 잠금화면 확인이 없을 때 로그오프까지
const ULONGLONG kParentCooldownMs = 60 * 1000;    // 부모(비제어 계정) 5회 오류 시 대기

struct SessionInfo {
    std::wstring user;
    HANDLE agentProc = nullptr;
    ULONGLONG lastLaunch = 0;
    ULONGLONG lastHeartbeat = 0;
    ULONGLONG lastLockConfirm = 0;
    ULONGLONG mustLockSince = 0;
    bool taskMgrApplied = false;
};

struct Token {
    std::wstring user;
    ULONGLONG expiry = 0;
    std::wstring pendingTotp;
};

struct Forced {
    ULONGLONG deadline;
    std::wstring user;
    FailureAction action;
};

struct Notice {
    int seq = 0;
    ULONGLONG tick = 0;
    std::wstring text;
};

struct ClientCtx {
    std::wstring user;
    DWORD session = 0;
    bool elevated = false;
};

class Guard {
public:
    Guard() { InitializeCriticalSection(&cs_); }

    void Load() {
        Lock l(this);
        std::wstring text;
        bool ok = ReadTextFile(ConfigPath(), text) && ParseConfig(text, cfg_);
        if (!ok && ReadTextFile(ConfigPath() + L".bak", text) && ParseConfig(text, cfg_)) {
            LogEvent(L"설정 파일이 손상되어 백업에서 복원했습니다.");
            ok = true;
            dirty_ = true;
        }
        if (ok) CopyFileW(ConfigPath().c_str(), (ConfigPath() + L".bak").c_str(), FALSE);
        lastTick_ = GetTickCount64();
    }

    void Save() {
        if (WriteTextFileAtomic(ConfigPath(), SerializeConfig(cfg_, true))) {
            dirty_ = false;
            lastSave_ = GetTickCount64();
        }
    }

    void SaveNow() {
        Lock l(this);
        Save();
    }

    void Tick();
    std::vector<std::wstring> Handle(const std::vector<std::wstring>& req, const ClientCtx& ctx);

    void OnStop() {
        Lock l(this);
        Save();
        for (auto& kv : sessions_) {
            if (kv.second.taskMgrApplied) SetTaskMgrBlocked(kv.second.user, false);
            if (kv.second.agentProc) CloseHandle(kv.second.agentProc);
        }
        LogEvent(L"서비스 중지");
    }

private:
    struct Lock {
        Guard* g;
        explicit Lock(Guard* g) : g(g) { EnterCriticalSection(&g->cs_); }
        ~Lock() { LeaveCriticalSection(&g->cs_); }
    };

    CRITICAL_SECTION cs_;
    GlobalConfig cfg_;
    bool dirty_ = false;
    ULONGLONG lastSave_ = 0;
    ULONGLONG lastTick_ = 0;
    std::map<std::wstring, ULONGLONG> usedMs_;  // 1초 미만 누적분
    std::map<DWORD, SessionInfo> sessions_;
    std::map<std::wstring, Token> tokens_;
    std::map<std::wstring, int> parentFailures_;
    std::map<std::wstring, ULONGLONG> cooldownUntil_;
    std::vector<Forced> forced_;
    std::map<std::wstring, Notice> notices_;
    int noticeSeq_ = 0;

    void SetNotice(const std::wstring& user, const std::wstring& text) {
        Notice& n = notices_[user];
        n.seq = ++noticeSeq_;
        n.tick = GetTickCount64();
        n.text = text;
    }

    const Forced* ForcedFor(const std::wstring& user) const {
        for (auto& f : forced_)
            if (_wcsicmp(f.user.c_str(), user.c_str()) == 0) return &f;
        return nullptr;
    }

    // 오류 1회 기록. 남은 시도 횟수 반환 (0이면 강제 조치 예약됨)
    int RegisterFailure(const ClientCtx& ctx, const wchar_t* what);
    void ResetFailures(const ClientCtx& ctx) {
        if (ControlledUser* cu = cfg_.FindUser(ctx.user)) {
            if (cu->state.failedAttempts) {
                cu->state.failedAttempts = 0;
                dirty_ = true;
            }
        }
        parentFailures_.erase(ctx.user);
    }

    std::wstring IssueToken(const std::wstring& user) {
        // 만료된 토큰 정리
        ULONGLONG now = GetTickCount64();
        for (auto it = tokens_.begin(); it != tokens_.end();) it = (it->second.expiry < now) ? tokens_.erase(it) : ++it;
        std::wstring t = ToHex(RandomBytes(16));
        tokens_[t] = Token{user, now + kTokenLifetimeMs, L""};
        return t;
    }

    Token* CheckToken(const std::wstring& t) {
        auto it = tokens_.find(t);
        if (it == tokens_.end() || it->second.expiry < GetTickCount64()) return nullptr;
        it->second.expiry = GetTickCount64() + kTokenLifetimeMs;
        return &it->second;
    }

    void EnsureAgent(DWORD sessionId, SessionInfo& si, ULONGLONG now);
    void Extend(ControlledUser& cu, int minutes, const std::wstring& by);
    std::wstring PolicySummary(const ControlledUser& cu);
};

Guard g_guard;

int Guard::RegisterFailure(const ClientCtx& ctx, const wchar_t* what) {
    ControlledUser* cu = cfg_.FindUser(ctx.user);
    int maxF = std::max(1, cfg_.maxFailed);
    if (cu && cu->policy.enabled) {
        cu->state.failedAttempts++;
        dirty_ = true;
        LogEvent(L"[" + ctx.user + L"] 인증 실패(" + what + L") " + std::to_wstring(cu->state.failedAttempts) + L"/" +
                 std::to_wstring(maxF));
        if (cu->state.failedAttempts >= maxF) {
            cu->state.failedAttempts = 0;  // 재부팅 후 무한 종료 방지
            cu->state.forcedCount++;
            if (!ForcedFor(cu->name)) forced_.push_back({GetTickCount64() + kForcedDelayMs, cu->name, cfg_.failureAction});
            LogEvent(L"[" + ctx.user + L"] 암호 " + std::to_wstring(maxF) + L"회 오류 - 강제 " +
                     (cfg_.failureAction == FailureAction::Shutdown ? L"종료" : L"로그오프") + L" 예약");
            Save();
            return 0;
        }
        Save();
        return maxF - cu->state.failedAttempts;
    }
    int& n = parentFailures_[ctx.user];
    n++;
    if (n >= maxF) {
        n = 0;
        cooldownUntil_[ctx.user] = GetTickCount64() + kParentCooldownMs;
        LogEvent(L"[" + ctx.user + L"] 인증 " + std::to_wstring(maxF) + L"회 실패 - 1분간 입력 제한");
        return 0;
    }
    return maxF - n;
}

void Guard::Extend(ControlledUser& cu, int minutes, const std::wstring& by) {
    int64_t now = UnixNow();
    UserState& s = cu.state;
    if (minutes > 0) {
        s.overrideUntil = std::max<int64_t>(now, s.overrideUntil) + (int64_t)minutes * 60;
        s.manualLock = false;
        SetNotice(cu.name, by + L" 사용 시간을 " + FormatDuration((int64_t)minutes * 60) + L" 연장했습니다.");
    } else if (minutes == -1) {
        s.unlimitedToday = true;
        s.manualLock = false;
        SetNotice(cu.name, by + L" 오늘 사용 시간 제한을 해제했습니다.");
    } else if (minutes == -2) {
        s.manualLock = false;
        SetNotice(cu.name, by + L" 잠금을 해제했습니다.");
    } else {
        s.overrideUntil = 0;
        s.unlimitedToday = false;
        SetNotice(cu.name, L"연장이 취소되어 원래 사용시간 설정이 적용됩니다.");
    }
    LogEvent(L"[" + cu.name + L"] 연장/해제 " + std::to_wstring(minutes) + L"분 (" + by + L")");
    dirty_ = true;
    Save();
}

std::wstring Guard::PolicySummary(const ControlledUser& cu) {
    const UserPolicy& p = cu.policy;
    if (!p.enabled) return L"사용시간 제어가 꺼져 있습니다.";
    std::wstring s = L"평일 " + (p.weekdayLimitMin > 0 ? FormatDuration((int64_t)p.weekdayLimitMin * 60) : L"제한 없음") +
                     L", 주말 " + (p.weekendLimitMin > 0 ? FormatDuration((int64_t)p.weekendLimitMin * 60) : L"제한 없음");
    if (p.useWindow) s += L", 사용 가능 " + FormatHHMM(p.windowStartMin) + L"~" + FormatHHMM(p.windowEndMin);
    return s;
}

void Guard::EnsureAgent(DWORD sessionId, SessionInfo& si, ULONGLONG now) {
    if (si.agentProc) {
        if (WaitForSingleObject(si.agentProc, 0) == WAIT_TIMEOUT) return;
        CloseHandle(si.agentProc);
        si.agentProc = nullptr;
    }
    // 서비스 재시작 등으로 핸들은 없지만 에이전트가 살아 있으면(하트비트) 새로 띄우지 않는다
    if (si.lastHeartbeat && now - si.lastHeartbeat < 5000) return;
    if (now - si.lastLaunch < 2000) return;
    si.lastLaunch = now;

    HANDLE userToken = nullptr;
    if (!WTSQueryUserToken(sessionId, &userToken)) return;
    void* env = nullptr;
    CreateEnvironmentBlock(&env, userToken, FALSE);
    std::wstring exe = ExePath();
    std::wstring cmd = L"\"" + exe + L"\" /agent";
    STARTUPINFOW si2{sizeof(si2)};
    wchar_t desktop[] = L"winsta0\\default";
    si2.lpDesktop = desktop;
    PROCESS_INFORMATION pi{};
    if (CreateProcessAsUserW(userToken, exe.c_str(), &cmd[0], nullptr, nullptr, FALSE,
                             CREATE_UNICODE_ENVIRONMENT | NORMAL_PRIORITY_CLASS, env, nullptr, &si2, &pi)) {
        si.agentProc = pi.hProcess;
        CloseHandle(pi.hThread);
    } else {
        LogEvent(L"에이전트 실행 실패: " + LastErrorText());
    }
    if (env) DestroyEnvironmentBlock(env);
    CloseHandle(userToken);
}

static std::wstring SessionUser(DWORD id) {
    LPWSTR name = nullptr;
    DWORD bytes = 0;
    std::wstring out;
    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, id, WTSUserName, &name, &bytes) && name) out = name;
    if (name) WTSFreeMemory(name);
    return out;
}

// MinGW 헤더에 없는 WTSSessionInfoEx 정의 (Windows SDK wtsapi32.h와 동일한 배치)
struct GtWtsInfoExLevel1 {
    ULONG SessionId;
    WTS_CONNECTSTATE_CLASS SessionState;
    LONG SessionFlags;
    WCHAR WinStationName[33];
    WCHAR UserName[21];
    WCHAR DomainName[18];
    LARGE_INTEGER LogonTime, ConnectTime, DisconnectTime, LastInputTime, CurrentTime;
    DWORD IncomingBytes, OutgoingBytes, IncomingFrames, OutgoingFrames, IncomingCompressedBytes, OutgoingCompressedBytes;
};
struct GtWtsInfoEx {
    DWORD Level;
    GtWtsInfoExLevel1 Level1;
};
const int kWtsSessionInfoEx = 25;
const LONG kWtsSessionStateLock = 0;

static bool IsWindowsSessionLocked(DWORD id) {
    GtWtsInfoEx* info = nullptr;
    DWORD bytes = 0;
    bool locked = false;
    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, id, (WTS_INFO_CLASS)kWtsSessionInfoEx, (LPWSTR*)&info,
                                    &bytes) &&
        info) {
        if (info->Level == 1 && bytes >= sizeof(GtWtsInfoEx)) locked = (info->Level1.SessionFlags == kWtsSessionStateLock);
    }
    if (info) WTSFreeMemory(info);
    return locked;
}

void Guard::Tick() {
    Lock l(this);
    ULONGLONG now = GetTickCount64();
    ULONGLONG delta = now - lastTick_;
    lastTick_ = now;
    if (delta > 5000) delta = 0;  // 절전/최대 절전에서 깨어난 경우 그 시간은 세지 않는다

    LocalNow ln = GetLocalNow();
    for (auto& u : cfg_.users) {
        if (Rollover(u.state, ln.date)) {
            usedMs_[u.name] = 0;
            dirty_ = true;
        }
    }

    // 활성 세션 수집
    std::set<DWORD> active;
    std::set<std::wstring> counting;
    WTS_SESSION_INFOW* list = nullptr;
    DWORD count = 0;
    if (WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &list, &count)) {
        for (DWORD i = 0; i < count; i++) {
            if (list[i].State != WTSActive) continue;
            DWORD id = list[i].SessionId;
            std::wstring user = SessionUser(id);
            if (user.empty()) continue;
            ControlledUser* cu = cfg_.FindUser(user);
            if (!cu || !cu->policy.enabled) continue;
            active.insert(id);
            SessionInfo& si = sessions_[id];
            if (_wcsicmp(si.user.c_str(), user.c_str()) != 0) si = SessionInfo{user};

            if (cfg_.blockTaskMgr && !si.taskMgrApplied) si.taskMgrApplied = SetTaskMgrBlocked(user, true);
            if (!cfg_.blockTaskMgr && si.taskMgrApplied) {
                SetTaskMgrBlocked(user, false);
                si.taskMgrApplied = false;
            }

            Status st = Evaluate(cu->policy, cu->state, ln);
            bool mustLock = st.locked || ForcedFor(user) != nullptr;
            if (!mustLock && !IsWindowsSessionLocked(id)) counting.insert(cu->name);

            EnsureAgent(id, si, now);

            // 잠금화면이 실제로 떠 있는지 확인. 에이전트를 강제로 끄는 등 잠금을 피하면 로그오프.
            if (mustLock) {
                if (!si.mustLockSince) si.mustLockSince = now;
                ULONGLONG ref = std::max(si.mustLockSince, si.lastLockConfirm);
                if (now - ref > kLockGraceMs) {
                    LogEvent(L"[" + user + L"] 잠금화면 확인 불가 - 세션 로그오프");
                    LogoffSession(id);
                    si.mustLockSince = now;  // 연속 호출 방지
                }
            } else {
                si.mustLockSince = 0;
            }
        }
        WTSFreeMemory(list);
    }
    // 끝난 세션 정리
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        if (active.count(it->first)) {
            ++it;
            continue;
        }
        if (it->second.agentProc) CloseHandle(it->second.agentProc);
        it = sessions_.erase(it);
    }

    // 사용 시간 누적 (같은 계정이 여러 세션이어도 한 번만)
    for (auto& name : counting) {
        ControlledUser* cu = cfg_.FindUser(name);
        if (!cu) continue;
        ULONGLONG& ms = usedMs_[name];
        ms += delta;
        while (ms >= 1000) {
            ms -= 1000;
            cu->state.usedSec++;
            dirty_ = true;
        }
    }

    // 예약된 강제 조치 실행
    for (auto it = forced_.begin(); it != forced_.end();) {
        if (now < it->deadline) {
            ++it;
            continue;
        }
        Forced f = *it;
        it = forced_.erase(it);
        Save();
        if (f.action == FailureAction::Shutdown) {
            LogEvent(L"[" + f.user + L"] 암호 오류 초과로 PC 강제 종료 실행");
            ShutdownMachine(L"부모 암호를 여러 번 잘못 입력하여 컴퓨터를 종료합니다.");
        } else {
            LogEvent(L"[" + f.user + L"] 암호 오류 초과로 강제 로그오프 실행");
            for (auto& kv : sessions_)
                if (_wcsicmp(kv.second.user.c_str(), f.user.c_str()) == 0) LogoffSession(kv.first);
        }
    }

    if (dirty_ && now - lastSave_ > 30000) Save();
}

std::vector<std::wstring> Guard::Handle(const std::vector<std::wstring>& req, const ClientCtx& ctx) {
    Lock l(this);
    auto err = [](const std::wstring& m) { return std::vector<std::wstring>{L"ERR", m}; };
    if (req.empty()) return err(L"잘못된 요청");
    const std::wstring& cmd = req[0];
    auto arg = [&](size_t i) -> std::wstring { return i < req.size() ? req[i] : L""; };
    ULONGLONG now = GetTickCount64();
    ControlledUser* self = cfg_.FindUser(ctx.user);

    if (cmd == L"PING") return {L"OK", GT_VERSION};

    if (cmd == L"STATUS") {
        SessionInfo* si = nullptr;
        auto it = sessions_.find(ctx.session);
        if (it != sessions_.end() && _wcsicmp(it->second.user.c_str(), ctx.user.c_str()) == 0) si = &it->second;
        if (si) {
            si->lastHeartbeat = now;
            if (arg(1) == L"1") si->lastLockConfirm = now;
        }
        LocalNow ln = GetLocalNow();
        bool controlled = self && self->policy.enabled;
        Status st;
        if (controlled) {
            if (Rollover(self->state, ln.date)) dirty_ = true;
            st = Evaluate(self->policy, self->state, ln);
        }
        const Forced* f = controlled ? ForcedFor(ctx.user) : nullptr;
        long long countdown = f ? (long long)((f->deadline > now ? f->deadline - now : 0) + 999) / 1000 : -1;
        Notice n;
        auto nit = notices_.find(ctx.user);
        if (nit != notices_.end() && now - nit->second.tick < 120000) n = nit->second;
        UserPolicy p = controlled ? self->policy : UserPolicy();
        return {L"OK",
                cfg_.IsConfigured() ? L"1" : L"0",
                controlled ? L"1" : L"0",
                (st.locked || f) ? L"1" : L"0",
                std::to_wstring((int)st.reason),
                std::to_wstring(st.remainingSec),
                std::to_wstring(st.limitSec),
                std::to_wstring(controlled ? self->state.usedSec : 0),
                p.useWindow ? L"1" : L"0",
                FormatHHMM(p.windowStartMin),
                FormatHHMM(p.windowEndMin),
                std::to_wstring(controlled ? self->state.failedAttempts : 0),
                std::to_wstring(cfg_.maxFailed),
                std::to_wstring(countdown),
                cfg_.totpSecret.empty() ? L"0" : L"1",
                JoinInts(p.warnings),
                p.lockMessage,
                std::to_wstring(n.seq),
                n.text,
                controlled ? ReasonText(st.reason, p, ln.weekday) : L"",
                st.overrideActive ? L"1" : L"0",
                std::to_wstring((int)cfg_.failureAction)};
    }

    if (cmd == L"SETUP") {
        if (cfg_.IsConfigured()) return err(L"이미 부모 암호가 설정되어 있습니다.");
        if (!ctx.elevated) return err(L"최초 설정은 관리자 권한으로 실행해야 합니다.");
        std::wstring pw = arg(1);
        if (pw.size() < 4) return err(L"암호는 4자 이상이어야 합니다.");
        cfg_.passwordHash = HashSecret(pw);
        std::wstring code = GenerateRecoveryCode();
        cfg_.recoveryHash = HashSecret(NormalizeRecoveryCode(code));
        Save();
        LogEvent(L"부모 암호 최초 설정 (" + ctx.user + L")");
        return {L"OK", code, IssueToken(ctx.user)};
    }

    if (!cfg_.IsConfigured()) return err(L"아직 부모 암호가 설정되지 않았습니다. 관리자 계정에서 설정을 먼저 진행하세요.");

    if (cmd == L"AUTH") {
        auto cd = cooldownUntil_.find(ctx.user);
        if (cd != cooldownUntil_.end() && cd->second > now)
            return {L"ERR", L"입력 제한 중입니다. 잠시 후 다시 시도하세요.", L"0"};
        if (self && ForcedFor(ctx.user)) return {L"ERR", L"강제 종료가 진행 중입니다.", L"0"};
        std::wstring method = arg(1);
        bool ok = false;
        std::wstring failMsg = L"암호가 올바르지 않습니다.";
        if (method == L"PW") {
            ok = VerifySecret(arg(2), cfg_.passwordHash);
        } else if (method == L"RECOVERY") {
            ok = VerifySecret(NormalizeRecoveryCode(arg(2)), cfg_.recoveryHash);
            failMsg = L"복구 코드가 올바르지 않습니다.";
        } else if (method == L"ADMIN") {
            std::wstring e;
            ok = VerifyWindowsAdmin(arg(2), arg(3), e);
            if (!ok) failMsg = e;
        } else {
            return err(L"알 수 없는 인증 방식");
        }
        if (!ok) {
            int left = RegisterFailure(ctx, method.c_str());
            if (left == 0 && self) failMsg += L"\n허용 횟수를 넘어 컴퓨터가 곧 종료됩니다.";
            return {L"ERR", failMsg, std::to_wstring(left)};
        }
        ResetFailures(ctx);
        LogEvent(L"[" + ctx.user + L"] 부모 인증 성공 (" + method + L")");
        return {L"OK", IssueToken(ctx.user)};
    }

    if (cmd == L"OTP") {
        if (!self || !self->policy.enabled) return err(L"모바일 인증코드는 자녀 계정의 잠금 화면에서만 사용할 수 있습니다.");
        if (cfg_.totpSecret.empty()) return err(L"모바일 연동이 설정되지 않았습니다.");
        if (ForcedFor(ctx.user)) return {L"ERR", L"강제 종료가 진행 중입니다.", L"0"};
        int64_t step = TotpVerify(Base32Decode(cfg_.totpSecret), arg(1), UnixNow(), cfg_.totpLastStep);
        if (step < 0) {
            int left = RegisterFailure(ctx, L"OTP");
            return {L"ERR", L"인증코드가 올바르지 않거나 이미 사용된 코드입니다.", std::to_wstring(left)};
        }
        cfg_.totpLastStep = step;
        ResetFailures(ctx);
        Extend(*self, cfg_.otpExtensionMin, L"부모님(모바일 인증)이");
        return {L"OK", std::to_wstring(cfg_.otpExtensionMin)};
    }

    if (cmd == L"LOCKSELF") {
        if (!self) return err(L"제어 대상 계정이 아닙니다.");
        self->state.manualLock = true;
        dirty_ = true;
        Save();
        return {L"OK"};
    }

    // ── 이하 부모 인증(토큰) 필요 ──
    Token* tok = CheckToken(arg(1));
    if (!tok) return err(L"인증이 만료되었습니다. 부모 암호를 다시 입력하세요.");
    if (_wcsicmp(tok->user.c_str(), ctx.user.c_str()) != 0) return err(L"인증 정보가 올바르지 않습니다.");

    auto target = [&](const std::wstring& name) -> ControlledUser* {
        return name.empty() ? self : cfg_.FindUser(name);
    };

    if (cmd == L"EXTEND") {
        ControlledUser* cu = target(arg(2));
        if (!cu) return err(L"제어 대상 계정을 찾을 수 없습니다.");
        Extend(*cu, (int)ToInt(arg(3), 0), L"부모님이");
        return {L"OK"};
    }
    if (cmd == L"LOCKUSER") {
        ControlledUser* cu = target(arg(2));
        if (!cu) return err(L"제어 대상 계정을 찾을 수 없습니다.");
        cu->state.manualLock = true;
        dirty_ = true;
        Save();
        return {L"OK"};
    }
    if (cmd == L"GETCFG") {
        for (auto& u : cfg_.users) Rollover(u.state, GetLocalNow().date);
        return {L"OK", SerializeConfig(cfg_, false)};
    }
    if (cmd == L"SETUSER") {
        std::wstring name = arg(2);
        if (name.empty()) return err(L"계정 이름이 없습니다.");
        ControlledUser* cu = cfg_.FindUser(name);
        if (!cu) {
            ControlledUser nu;
            nu.name = name;
            cfg_.users.push_back(nu);
            cu = &cfg_.users.back();
            LogEvent(L"제어 대상 계정 추가: " + name);
        }
        ParsePolicy(arg(3), cu->policy);
        dirty_ = true;
        Save();
        std::wstring summary = PolicySummary(*cu);
        SetNotice(cu->name, L"사용시간 설정이 적용되었습니다.\n" + summary);
        LogEvent(L"[" + cu->name + L"] 정책 변경: " + summary);
        return {L"OK", summary};
    }
    if (cmd == L"DELUSER") {
        std::wstring name = arg(2);
        auto it = std::find_if(cfg_.users.begin(), cfg_.users.end(),
                               [&](const ControlledUser& u) { return _wcsicmp(u.name.c_str(), name.c_str()) == 0; });
        if (it == cfg_.users.end()) return err(L"계정을 찾을 수 없습니다.");
        SetTaskMgrBlocked(it->name, false);
        LogEvent(L"제어 대상 계정 삭제: " + it->name);
        cfg_.users.erase(it);
        for (auto& kv : sessions_)
            if (_wcsicmp(kv.second.user.c_str(), name.c_str()) == 0) kv.second.taskMgrApplied = false;
        Save();
        return {L"OK"};
    }
    if (cmd == L"RESETTODAY") {
        ControlledUser* cu = target(arg(2));
        if (!cu) return err(L"계정을 찾을 수 없습니다.");
        cu->state.usedSec = 0;
        usedMs_[cu->name] = 0;
        SetNotice(cu->name, L"오늘 사용 시간이 초기화되었습니다.");
        LogEvent(L"[" + cu->name + L"] 오늘 사용량 초기화");
        Save();
        return {L"OK"};
    }
    if (cmd == L"SETGLOBAL") {
        cfg_.otpExtensionMin = (int)std::clamp<long long>(ToInt(arg(2), 30), 5, 240);
        cfg_.failureAction = ToInt(arg(3)) == 1 ? FailureAction::LogOff : FailureAction::Shutdown;
        cfg_.blockTaskMgr = ToInt(arg(4), 1) != 0;
        Save();
        return {L"OK"};
    }
    if (cmd == L"SETPW") {
        if (arg(2).size() < 4) return err(L"암호는 4자 이상이어야 합니다.");
        cfg_.passwordHash = HashSecret(arg(2));
        Save();
        LogEvent(L"부모 암호 변경 (" + ctx.user + L")");
        return {L"OK"};
    }
    if (cmd == L"NEWRECOVERY") {
        std::wstring code = GenerateRecoveryCode();
        cfg_.recoveryHash = HashSecret(NormalizeRecoveryCode(code));
        Save();
        LogEvent(L"복구 코드 재발급 (" + ctx.user + L")");
        return {L"OK", code};
    }
    if (cmd == L"TOTPBEGIN") {
        tok->pendingTotp = Base32Encode(RandomBytes(20));
        wchar_t host[MAX_COMPUTERNAME_LENGTH + 1];
        DWORD hl = MAX_COMPUTERNAME_LENGTH + 1;
        if (!GetComputerNameW(host, &hl)) wcscpy(host, L"PC");
        std::wstring uri = L"otpauth://totp/" GT_PRODUCT_NAME L":" + std::wstring(host) + L"?secret=" + tok->pendingTotp +
                           L"&issuer=" GT_PRODUCT_NAME L"&digits=6&period=30";
        for (auto& ch : uri)
            if (ch == L' ') ch = L'_';
        return {L"OK", tok->pendingTotp, uri};
    }
    if (cmd == L"TOTPCONFIRM") {
        if (tok->pendingTotp.empty()) return err(L"먼저 연동을 시작하세요.");
        int64_t step = TotpVerify(Base32Decode(tok->pendingTotp), arg(2), UnixNow(), 0);
        if (step < 0) return err(L"인증코드가 맞지 않습니다. 스마트폰 시간이 정확한지 확인하세요.");
        cfg_.totpSecret = tok->pendingTotp;
        cfg_.totpLastStep = step;
        tok->pendingTotp.clear();
        Save();
        LogEvent(L"모바일 OTP 연동 완료 (" + ctx.user + L")");
        return {L"OK"};
    }
    if (cmd == L"TOTPOFF") {
        cfg_.totpSecret.clear();
        Save();
        LogEvent(L"모바일 OTP 연동 해제 (" + ctx.user + L")");
        return {L"OK"};
    }
    if (cmd == L"LISTACCOUNTS") {
        std::vector<std::wstring> out{L"OK"};
        for (auto& a : ListLocalAccounts()) {
            out.push_back(a.name);
            out.push_back(a.isAdmin ? L"1" : L"0");
        }
        return out;
    }
    return err(L"알 수 없는 명령: " + cmd);
}

// ───────── 파이프 서버 ─────────

bool GetClientCtx(HANDLE pipe, ClientCtx& ctx) {
    ULONG sid = 0;
    GetNamedPipeClientSessionId(pipe, &sid);
    ctx.session = sid;
    if (!ImpersonateNamedPipeClient(pipe)) return false;
    HANDLE token = nullptr;
    bool ok = false;
    if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token)) {
        DWORD len = 0;
        GetTokenInformation(token, TokenUser, nullptr, 0, &len);
        std::vector<BYTE> buf(len);
        if (len && GetTokenInformation(token, TokenUser, buf.data(), len, &len)) {
            wchar_t name[256], dom[256];
            DWORD n1 = 256, n2 = 256;
            SID_NAME_USE use;
            if (LookupAccountSidW(nullptr, ((TOKEN_USER*)buf.data())->User.Sid, name, &n1, dom, &n2, &use)) {
                ctx.user = name;
                ok = true;
            }
        }
        BYTE adminSid[SECURITY_MAX_SID_SIZE];
        DWORD sz = sizeof(adminSid);
        BOOL member = FALSE;
        if (CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, adminSid, &sz) &&
            CheckTokenMembership(token, adminSid, &member))
            ctx.elevated = member != FALSE;
        CloseHandle(token);
    }
    RevertToSelf();
    return ok;
}

DWORD WINAPI ClientThread(LPVOID param) {
    HANDLE pipe = (HANDLE)param;
    std::vector<wchar_t> buf(32 * 1024);
    std::wstring msg;
    DWORD read = 0;
    BOOL ok;
    do {
        ok = ReadFile(pipe, buf.data(), (DWORD)(buf.size() * sizeof(wchar_t)), &read, nullptr);
        if (!ok && GetLastError() != ERROR_MORE_DATA) break;
        msg.append(buf.data(), read / sizeof(wchar_t));
        if (msg.size() > 256 * 1024) break;
    } while (!ok);
    if (ok) {
        ClientCtx ctx;
        std::vector<std::wstring> reply;
        if (GetClientCtx(pipe, ctx))
            reply = g_guard.Handle(SplitFields(msg), ctx);
        else
            reply = {L"ERR", L"클라이언트 확인 실패"};
        std::wstring out = JoinFields(reply);
        DWORD written = 0;
        WriteFile(pipe, out.data(), (DWORD)(out.size() * sizeof(wchar_t)), &written, nullptr);
        FlushFileBuffers(pipe);
    }
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
    return 0;
}

DWORD WINAPI PipeServerThread(LPVOID) {
    PSECURITY_DESCRIPTOR sd = nullptr;
    // 로그인한 사용자: 읽기/쓰기(인스턴스 생성 권한 없음), SYSTEM/관리자: 전체
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;0x12019b;;;AU)(A;;GA;;;SY)(A;;GA;;;BA)", SDDL_REVISION_1,
                                                         &sd, nullptr);
    SECURITY_ATTRIBUTES sa{sizeof(sa), sd, FALSE};
    bool first = true;
    for (;;) {
        HANDLE pipe = CreateNamedPipeW(
            GT_PIPE_NAME, PIPE_ACCESS_DUPLEX | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES,
            128 * 1024, 64 * 1024, 0, &sa);
        if (pipe == INVALID_HANDLE_VALUE) {
            LogEvent(L"파이프 생성 실패: " + LastErrorText());
            Sleep(1000);
            continue;
        }
        first = false;
        if (ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED) {
            HANDLE th = CreateThread(nullptr, 0, ClientThread, pipe, 0, nullptr);
            if (th)
                CloseHandle(th);
            else
                CloseHandle(pipe);
        } else {
            CloseHandle(pipe);
        }
    }
    return 0;
}

// ───────── 서비스 수명 ─────────

SERVICE_STATUS_HANDLE g_statusHandle = nullptr;
SERVICE_STATUS g_status{};
HANDLE g_stopEvent = nullptr;

void ReportStatus(DWORD state, DWORD exitCode = NO_ERROR) {
    g_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_status.dwCurrentState = state;
    g_status.dwWin32ExitCode = exitCode;
    g_status.dwControlsAccepted = (state == SERVICE_RUNNING) ? (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN) : 0;
    g_status.dwWaitHint = 3000;
    if (g_statusHandle) SetServiceStatus(g_statusHandle, &g_status);
}

DWORD WINAPI CtrlHandler(DWORD ctrl, DWORD, LPVOID, LPVOID) {
    switch (ctrl) {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        ReportStatus(SERVICE_STOP_PENDING);
        SetEvent(g_stopEvent);
        return NO_ERROR;
    case SERVICE_CONTROL_INTERROGATE:
        return NO_ERROR;
    }
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void RunLoop() {
    CreateProtectedDataDir();
    g_guard.Load();
    LogEvent(L"서비스 시작 (v" GT_VERSION L")");
    HANDLE th = CreateThread(nullptr, 0, PipeServerThread, nullptr, 0, nullptr);
    if (th) CloseHandle(th);
    while (WaitForSingleObject(g_stopEvent, 1000) == WAIT_TIMEOUT) g_guard.Tick();
    g_guard.OnStop();
}

void WINAPI ServiceMain(DWORD, LPWSTR*) {
    g_statusHandle = RegisterServiceCtrlHandlerExW(GT_SERVICE_NAME, CtrlHandler, nullptr);
    if (!g_statusHandle) return;
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    ReportStatus(SERVICE_RUNNING);
    RunLoop();
    ReportStatus(SERVICE_STOPPED);
}

}  // namespace

int RunService() {
    wchar_t name[] = GT_SERVICE_NAME;
    SERVICE_TABLE_ENTRYW table[] = {{name, ServiceMain}, {nullptr, nullptr}};
    if (!StartServiceCtrlDispatcherW(table)) return 1;
    return 0;
}

// 개발/테스트용: 서비스 등록 없이 현재 프로세스에서 서비스 로직 실행 (관리자 권한 필요)
int RunServiceForeground() {
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    SetConsoleCtrlHandler(
        [](DWORD) -> BOOL {
            SetEvent(g_stopEvent);
            return TRUE;
        },
        TRUE);
    RunLoop();
    return 0;
}

}  // namespace gt
