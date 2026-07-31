# Sprint 0 — 치명적 보안 결함 수정 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 비밀번호 검증이 실제로 동작하고, 잠금이 모든 모니터에서 실제로 잠기며, 시스템 시계를 조작해도 시간이 늘어나지 않는 상태를 만든다.

**Architecture:** 보안 판정 로직을 View 코드비하인드에서 걷어내어 테스트 가능한 서비스 클래스(`PasswordGate`, `LockWindowLayout`, `MouseBlockPolicy`, `ITimeSource`)로 옮긴다. View는 이 서비스들을 호출만 하고 스스로 판정하지 않는다. 이를 위해 `MainViewModel`에 생성자 주입 이음새(`IPasswordPrompt`, `ISettingsRepository`, `IUiDispatcher`)를 만든다.

**Tech Stack:** .NET 8 (net8.0-windows), WPF, Windows Forms interop, CommunityToolkit.Mvvm 8.2.2, xunit 2.9.2

## Global Constraints

- 대상 SDK: **.NET SDK 8.0.411** (설치 확인됨). 모든 프로젝트 `TargetFramework`는 `net8.0-windows`.
- 테스트 프레임워크: **xunit 2.9.2**, `Microsoft.NET.Test.Sdk 17.11.1`, `xunit.runner.visualstudio 2.8.2`.
- **`GameTimerPro/Services/PasswordManager.cs`는 수정하지 않는다.** PBKDF2 구현이 이미 올바르다.
- 모든 사용자 노출 문자열은 **한국어**를 유지한다.
- **보안 판정 로직은 `Views/` 아래 코드비하인드에 두지 않는다.** 검증은 `Services/` 클래스에서만 수행하고 View는 결과를 표시만 한다. (P0-1 재발 방지 규칙)
- **Fail-closed 원칙:** 비밀번호 해시가 없거나 상태 판단이 불확실하면 "허용"이 아니라 "거부/잠금 유지"로 동작한다.
- 커밋 메시지는 Conventional Commits (`feat:`, `fix:`, `test:`, `refactor:`, `chore:`)를 사용한다.
- 작업 브랜치: `sprint0/critical-security-fixes` (master에 직접 커밋하지 않는다).

---

## File Structure

### 새로 만드는 파일

| 파일 | 책임 |
|---|---|
| `Tests/GameTimerPro.Tests/GameTimerPro.Tests.csproj` | 테스트 프로젝트 정의 |
| `Tests/GameTimerPro.Tests/PasswordManagerTests.cs` | 기존 해싱 구현 회귀 테스트 |
| `GameTimerPro/Services/PasswordGate.cs` | 비밀번호 검증 + 실패 횟수 + 지수 백오프 잠금. **모든 비밀번호 판정의 단일 진입점** |
| `Tests/GameTimerPro.Tests/PasswordGateTests.cs` | `PasswordGate` 단위 테스트 |
| `GameTimerPro/Services/IPasswordPrompt.cs` | 비밀번호 확인 UI 추상화 (ViewModel ↔ Dialog 이음새) |
| `GameTimerPro/Services/IUiDispatcher.cs` | UI 스레드 마샬링 추상화 (`WpfUiDispatcher`, 테스트용 즉시 실행) |
| `GameTimerPro/Data/ISettingsRepository.cs` | 설정 저장소 추상화 |
| `Tests/GameTimerPro.Tests/Fakes/FakePasswordPrompt.cs` | 테스트용 프롬프트 |
| `Tests/GameTimerPro.Tests/Fakes/FakeSettingsRepository.cs` | 테스트용 설정 저장소 |
| `Tests/GameTimerPro.Tests/Fakes/FakeTimeSource.cs` | 테스트용 시간 소스 |
| `Tests/GameTimerPro.Tests/MainViewModelTests.cs` | 비밀번호 게이팅 동작 테스트 |
| `GameTimerPro/Services/DialogPasswordPrompt.cs` | `IPasswordPrompt`의 실제 WPF 구현 |
| `GameTimerPro/Services/LockWindowLayout.cs` | 모니터 목록 → 잠금 창 배치 계산 (순수 함수) |
| `Tests/GameTimerPro.Tests/LockWindowLayoutTests.cs` | 배치 계산 테스트 |
| `GameTimerPro/Views/BlockerWindow.xaml(.cs)` | 보조 모니터용 입력 차단 창 (비밀번호 UI 없음) |
| `GameTimerPro/Helpers/WindowsApiHelper.cs` | `SetWindowPos`, `GetForegroundWindow` P/Invoke |
| `GameTimerPro/Helpers/MouseBlockPolicy.cs` | 마우스 이벤트 차단 판정 (순수 함수) |
| `Tests/GameTimerPro.Tests/MouseBlockPolicyTests.cs` | 차단 판정 테스트 |
| `GameTimerPro/Services/ITimeSource.cs` | 단조 시계 + 벽시계 추상화 |
| `Tests/GameTimerPro.Tests/TimerManagerTests.cs` | 타이머·알림·시계 조작 테스트 |

### 수정하는 파일

| 파일 | 변경 내용 |
|---|---|
| `GameTimerPro/GameTimerPro.csproj` | publish 전용 속성 제거 (테스트 프로젝트 참조 가능하게) |
| `GameTimerPro.sln` | 테스트 프로젝트 추가 |
| `GameTimerPro/Views/PasswordDialog.xaml.cs` | `PasswordGate`로 실제 검증 |
| `GameTimerPro/ViewModels/MainViewModel.cs` | 생성자 주입, 명령에 비밀번호 게이트 적용, 무검증 public 래퍼 제거 |
| `GameTimerPro/MainWindow.xaml` | `Click` → `Command` 바인딩 전환 |
| `GameTimerPro/MainWindow.xaml.cs` | 중복 로직 제거, 입력 검증만 남김 |
| `GameTimerPro/Views/LockScreen.xaml.cs` | `PasswordGate` 사용, 백오프 안내 표시 |
| `GameTimerPro/Services/LockManager.cs` | 전 모니터 잠금, `ShowDialog` → `Show`, 훅 실패 보고 |
| `GameTimerPro/Helpers/KeyboardHook.cs` | `Install()` 반환값으로 실패 보고 |
| `GameTimerPro/Helpers/MouseHook.cs` | `MouseBlockPolicy` 적용해 실제 차단 |
| `GameTimerPro/Services/TimerManager.cs` | 단조 시계 기반, 알림 창 버그 수정, 시계 조작 감지 |
| `GameTimerPro/App.xaml.cs` | 테스트 알림 제거, 아이콘 로드 수정, 단일 인스턴스 |
| `GameTimerPro/Views/SettingsWindow.xaml.cs` | 로딩 중 `AutoStart` 이벤트 억제 |

---

## Task 1: 테스트 인프라 구축

**Files:**
- Modify: `GameTimerPro/GameTimerPro.csproj:20-25`
- Create: `Tests/GameTimerPro.Tests/GameTimerPro.Tests.csproj`
- Create: `Tests/GameTimerPro.Tests/PasswordManagerTests.cs`
- Modify: `GameTimerPro.sln`
- Create: `publish.ps1`

**Interfaces:**
- Consumes: 없음 (첫 태스크)
- Produces: `dotnet test` 명령이 동작하는 테스트 프로젝트. 이후 모든 태스크가 여기에 테스트를 추가한다.

**배경:** `GameTimerPro.csproj`가 `RuntimeIdentifier`/`SelfContained`를 PropertyGroup에 직접 두고 있어 테스트 프로젝트에서 참조하면 RID 불일치 오류가 발생한다. 이 속성들은 publish 시점 인자로 옮긴다. 부수 효과로 P1-8(179MB 배포본)의 압축 옵션도 함께 적용한다.

- [ ] **Step 1: 작업 브랜치 생성**

```powershell
git checkout -b sprint0/critical-security-fixes
```

- [ ] **Step 2: `GameTimerPro.csproj`에서 publish 전용 속성 제거**

`GameTimerPro/GameTimerPro.csproj`의 PropertyGroup을 아래로 교체한다.

```xml
  <PropertyGroup>
    <OutputType>WinExe</OutputType>
    <TargetFramework>net8.0-windows</TargetFramework>
    <Nullable>enable</Nullable>
    <ImplicitUsings>enable</ImplicitUsings>
    <UseWPF>true</UseWPF>
    <UseWindowsForms>true</UseWindowsForms>
    <ApplicationIcon>..\icon.ico</ApplicationIcon>

    <!-- 버전 정보 -->
    <Version>0.9.0</Version>
    <AssemblyVersion>0.9.0.0</AssemblyVersion>
    <FileVersion>0.9.0.0</FileVersion>
    <Product>PC Timer</Product>
    <Company>GameTimerPro</Company>
    <Copyright>Copyright © 2026</Copyright>

    <!-- 단일 파일 배포 설정은 publish.ps1 의 CLI 인자로 전달한다.
         csproj 에 두면 테스트 프로젝트가 이 프로젝트를 참조할 때 RID 불일치가 발생한다. -->
  </PropertyGroup>
```

- [ ] **Step 3: `publish.ps1` 생성**

프로젝트 루트에 생성한다.

```powershell
# GameTimer Pro 릴리스 빌드
# 사용법: .\publish.ps1
$ErrorActionPreference = 'Stop'

dotnet publish GameTimerPro/GameTimerPro.csproj `
    -c Release `
    -r win-x64 `
    --self-contained true `
    -p:PublishSingleFile=true `
    -p:EnableCompressionInSingleFile=true `
    -p:PublishReadyToRun=true `
    -p:IncludeNativeLibrariesForSelfExtract=true `
    -o publish/win-x64

Write-Output "빌드 완료: publish/win-x64"
Get-ChildItem publish/win-x64 -Filter *.exe |
    Select-Object Name, @{n = 'MB'; e = { [math]::Round($_.Length / 1MB, 1) } }
```

- [ ] **Step 4: 테스트 프로젝트 csproj 생성**

`Tests/GameTimerPro.Tests/GameTimerPro.Tests.csproj`

```xml
<Project Sdk="Microsoft.NET.Sdk">

  <PropertyGroup>
    <TargetFramework>net8.0-windows</TargetFramework>
    <Nullable>enable</Nullable>
    <ImplicitUsings>enable</ImplicitUsings>
    <UseWPF>true</UseWPF>
    <UseWindowsForms>true</UseWindowsForms>
    <IsPackable>false</IsPackable>
    <IsTestProject>true</IsTestProject>
  </PropertyGroup>

  <ItemGroup>
    <PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.11.1" />
    <PackageReference Include="xunit" Version="2.9.2" />
    <PackageReference Include="xunit.runner.visualstudio" Version="2.8.2" />
  </ItemGroup>

  <ItemGroup>
    <ProjectReference Include="..\..\GameTimerPro\GameTimerPro.csproj" />
  </ItemGroup>

</Project>
```

- [ ] **Step 5: 실패할 스모크 테스트 작성**

`Tests/GameTimerPro.Tests/PasswordManagerTests.cs`

```csharp
using GameTimerPro.Services;
using Xunit;

namespace GameTimerPro.Tests;

public class PasswordManagerTests
{
    [Fact]
    public void HashPassword_ThenVerify_ReturnsTrue()
    {
        var hash = PasswordManager.HashPassword("정답1234");

        Assert.True(PasswordManager.VerifyPassword("정답1234", hash));
    }

    [Fact]
    public void VerifyPassword_WithWrongPassword_ReturnsFalse()
    {
        var hash = PasswordManager.HashPassword("정답1234");

        Assert.False(PasswordManager.VerifyPassword("오답1234", hash));
    }

    [Fact]
    public void HashPassword_SameInputTwice_ProducesDifferentHashes()
    {
        // salt 가 매번 새로 생성되는지 확인
        var first = PasswordManager.HashPassword("동일한비밀번호");
        var second = PasswordManager.HashPassword("동일한비밀번호");

        Assert.NotEqual(first, second);
    }

    [Fact]
    public void VerifyPassword_WithMalformedHash_ReturnsFalseInsteadOfThrowing()
    {
        Assert.False(PasswordManager.VerifyPassword("아무거나", "이건Base64가아님!!!"));
    }
}
```

- [ ] **Step 6: 솔루션에 테스트 프로젝트 추가하고 실행**

```powershell
dotnet sln GameTimerPro.sln add Tests/GameTimerPro.Tests/GameTimerPro.Tests.csproj
dotnet test
```

기대 결과: **4개 테스트 모두 PASS.** (`PasswordManager`는 이미 올바르게 구현되어 있으므로 통과해야 정상이다. 실패하면 테스트 인프라 설정이 잘못된 것이다.)

빌드 오류 `NETSDK1201`이 나면 Step 2가 제대로 적용되지 않은 것이다.

- [ ] **Step 7: 커밋**

```powershell
git add GameTimerPro/GameTimerPro.csproj GameTimerPro.sln publish.ps1 Tests/
git commit -m "chore: xunit 테스트 프로젝트 추가 및 publish 설정 분리"
```

---

## Task 2: PasswordGate — 검증과 백오프의 단일 진입점

**Files:**
- Create: `GameTimerPro/Services/PasswordGate.cs`
- Test: `Tests/GameTimerPro.Tests/PasswordGateTests.cs`

**Interfaces:**
- Consumes: `PasswordManager.VerifyPassword(string, string)` (Task 1에서 회귀 테스트 완료)
- Produces:
  - `enum UnlockResult { Success, EmergencySuccess, Failed, LockedOut }`
  - `sealed class PasswordGate`
    - `PasswordGate(string passwordHash, string? emergencyHash = null, Func<DateTime>? utcNow = null)`
    - `UnlockResult TryUnlock(string? password)`
    - `int FailedAttempts { get; }`
    - `bool IsLockedOut { get; }`
    - `TimeSpan RemainingLockout { get; }`
    - `const int FreeAttempts = 5`

**배경:** P0-1(검증 부재)과 P1-3(무제한 시도)을 동시에 해결한다. 이 클래스가 유일한 판정 지점이 되어야 하며, 이후 `PasswordDialog`와 `LockScreen`이 모두 이것을 사용한다.

백오프 규칙: 5회까지는 자유. 6회째부터 30초 → 60초 → 120초 → 240초 → 300초(상한). 성공 시 초기화.

- [ ] **Step 1: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/PasswordGateTests.cs`

```csharp
using System;
using GameTimerPro.Services;
using Xunit;

namespace GameTimerPro.Tests;

public class PasswordGateTests
{
    private const string CorrectPassword = "부모1234";
    private const string EmergencyPassword = "긴급9999";

    private static string Hash(string password) => PasswordManager.HashPassword(password);

    /// <summary>테스트에서 시간을 임의로 전진시키기 위한 가짜 시계.</summary>
    private sealed class FakeClock
    {
        public DateTime UtcNow { get; private set; } = new DateTime(2026, 1, 1, 0, 0, 0, DateTimeKind.Utc);
        public void Advance(TimeSpan amount) => UtcNow += amount;
    }

    [Fact]
    public void TryUnlock_WithCorrectPassword_ReturnsSuccess()
    {
        var gate = new PasswordGate(Hash(CorrectPassword));

        Assert.Equal(UnlockResult.Success, gate.TryUnlock(CorrectPassword));
    }

    [Fact]
    public void TryUnlock_WithWrongPassword_ReturnsFailed()
    {
        var gate = new PasswordGate(Hash(CorrectPassword));

        Assert.Equal(UnlockResult.Failed, gate.TryUnlock("틀린비밀번호"));
        Assert.Equal(1, gate.FailedAttempts);
    }

    [Fact]
    public void TryUnlock_WithEmptyPassword_CountsAsFailure()
    {
        var gate = new PasswordGate(Hash(CorrectPassword));

        Assert.Equal(UnlockResult.Failed, gate.TryUnlock(""));
        Assert.Equal(UnlockResult.Failed, gate.TryUnlock(null));
        Assert.Equal(2, gate.FailedAttempts);
    }

    [Fact]
    public void TryUnlock_WithEmergencyPassword_ReturnsEmergencySuccess()
    {
        var gate = new PasswordGate(Hash(CorrectPassword), Hash(EmergencyPassword));

        Assert.Equal(UnlockResult.EmergencySuccess, gate.TryUnlock(EmergencyPassword));
    }

    [Fact]
    public void TryUnlock_FiveFailures_DoesNotLockOut()
    {
        var gate = new PasswordGate(Hash(CorrectPassword));

        for (var i = 0; i < 5; i++)
            Assert.Equal(UnlockResult.Failed, gate.TryUnlock("틀림"));

        Assert.False(gate.IsLockedOut);
    }

    [Fact]
    public void TryUnlock_SixthFailure_LocksOutForThirtySeconds()
    {
        var clock = new FakeClock();
        var gate = new PasswordGate(Hash(CorrectPassword), null, () => clock.UtcNow);

        for (var i = 0; i < 6; i++)
            gate.TryUnlock("틀림");

        Assert.True(gate.IsLockedOut);
        Assert.Equal(30, Math.Round(gate.RemainingLockout.TotalSeconds));
    }

    [Fact]
    public void TryUnlock_WhileLockedOut_RejectsEvenCorrectPassword()
    {
        var clock = new FakeClock();
        var gate = new PasswordGate(Hash(CorrectPassword), null, () => clock.UtcNow);

        for (var i = 0; i < 6; i++)
            gate.TryUnlock("틀림");

        // 잠금 대기 중에는 정답도 통과시키지 않는다 (브루트포스 억제의 핵심)
        Assert.Equal(UnlockResult.LockedOut, gate.TryUnlock(CorrectPassword));
    }

    [Fact]
    public void TryUnlock_AfterLockoutExpires_AcceptsCorrectPassword()
    {
        var clock = new FakeClock();
        var gate = new PasswordGate(Hash(CorrectPassword), null, () => clock.UtcNow);

        for (var i = 0; i < 6; i++)
            gate.TryUnlock("틀림");

        clock.Advance(TimeSpan.FromSeconds(31));

        Assert.False(gate.IsLockedOut);
        Assert.Equal(UnlockResult.Success, gate.TryUnlock(CorrectPassword));
    }

    [Fact]
    public void Lockout_DoublesEachFailureUpToFiveMinutes()
    {
        var clock = new FakeClock();
        var gate = new PasswordGate(Hash(CorrectPassword), null, () => clock.UtcNow);

        var expectedSeconds = new[] { 30d, 60d, 120d, 240d, 300d, 300d };

        for (var i = 0; i < 5; i++)
            gate.TryUnlock("틀림");            // 5회까지는 잠금 없음

        foreach (var expected in expectedSeconds)
        {
            gate.TryUnlock("틀림");
            Assert.Equal(expected, Math.Round(gate.RemainingLockout.TotalSeconds));
            clock.Advance(TimeSpan.FromSeconds(expected + 1));
        }
    }

    [Fact]
    public void TryUnlock_SuccessAfterFailures_ResetsCounter()
    {
        var gate = new PasswordGate(Hash(CorrectPassword));

        gate.TryUnlock("틀림");
        gate.TryUnlock("틀림");
        gate.TryUnlock(CorrectPassword);

        Assert.Equal(0, gate.FailedAttempts);
        Assert.False(gate.IsLockedOut);
    }

    [Fact]
    public void Constructor_WithEmptyHash_Throws()
    {
        // fail-closed: 해시가 없으면 게이트 자체를 만들 수 없어야 한다
        Assert.Throws<ArgumentException>(() => new PasswordGate(""));
        Assert.Throws<ArgumentException>(() => new PasswordGate(null!));
    }
}
```

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~PasswordGateTests"
```

기대 결과: **컴파일 오류** — `PasswordGate`, `UnlockResult`가 존재하지 않음.

- [ ] **Step 3: 최소 구현 작성**

`GameTimerPro/Services/PasswordGate.cs`

```csharp
using System;

namespace GameTimerPro.Services;

/// <summary>비밀번호 검증 시도의 결과.</summary>
public enum UnlockResult
{
    /// <summary>기본 비밀번호로 해제 성공.</summary>
    Success,

    /// <summary>긴급 비밀번호로 해제 성공. 호출자는 이 사실을 기록해야 한다.</summary>
    EmergencySuccess,

    /// <summary>비밀번호 불일치.</summary>
    Failed,

    /// <summary>연속 실패로 대기 중. 정답이라도 통과시키지 않는다.</summary>
    LockedOut
}

/// <summary>
/// 비밀번호 검증과 연속 실패 억제를 담당하는 단일 진입점.
/// 애플리케이션의 모든 비밀번호 판정은 반드시 이 클래스를 거친다.
/// View 코드비하인드에서 직접 <see cref="PasswordManager"/>를 호출하지 않는다.
/// </summary>
public sealed class PasswordGate
{
    /// <summary>잠금 없이 허용되는 연속 실패 횟수.</summary>
    public const int FreeAttempts = 5;

    private static readonly TimeSpan BaseLockout = TimeSpan.FromSeconds(30);
    private static readonly TimeSpan MaxLockout = TimeSpan.FromMinutes(5);

    private readonly string _passwordHash;
    private readonly string? _emergencyHash;
    private readonly Func<DateTime> _utcNow;

    private int _failedAttempts;
    private DateTime _lockedOutUntilUtc = DateTime.MinValue;

    /// <param name="passwordHash">필수. 비어 있으면 예외 — 해시 없이 게이트를 만들 수 없다.</param>
    /// <param name="emergencyHash">선택. 긴급 해제용 해시.</param>
    /// <param name="utcNow">테스트 주입용 시계. 기본값은 <see cref="DateTime.UtcNow"/>.</param>
    public PasswordGate(string passwordHash, string? emergencyHash = null, Func<DateTime>? utcNow = null)
    {
        if (string.IsNullOrWhiteSpace(passwordHash))
            throw new ArgumentException("비밀번호 해시가 필요합니다.", nameof(passwordHash));

        _passwordHash = passwordHash;
        _emergencyHash = emergencyHash;
        _utcNow = utcNow ?? (() => DateTime.UtcNow);
    }

    /// <summary>마지막 성공 이후 누적된 연속 실패 횟수.</summary>
    public int FailedAttempts => _failedAttempts;

    /// <summary>남은 대기 시간. 대기 중이 아니면 <see cref="TimeSpan.Zero"/>.</summary>
    public TimeSpan RemainingLockout
    {
        get
        {
            var remaining = _lockedOutUntilUtc - _utcNow();
            return remaining > TimeSpan.Zero ? remaining : TimeSpan.Zero;
        }
    }

    /// <summary>연속 실패로 대기 중인지 여부.</summary>
    public bool IsLockedOut => RemainingLockout > TimeSpan.Zero;

    /// <summary>비밀번호를 검증한다.</summary>
    public UnlockResult TryUnlock(string? password)
    {
        if (IsLockedOut)
            return UnlockResult.LockedOut;

        if (string.IsNullOrEmpty(password))
        {
            RegisterFailure();
            return UnlockResult.Failed;
        }

        if (PasswordManager.VerifyPassword(password, _passwordHash))
        {
            Reset();
            return UnlockResult.Success;
        }

        if (!string.IsNullOrWhiteSpace(_emergencyHash) &&
            PasswordManager.VerifyPassword(password, _emergencyHash))
        {
            Reset();
            return UnlockResult.EmergencySuccess;
        }

        RegisterFailure();
        return UnlockResult.Failed;
    }

    private void RegisterFailure()
    {
        _failedAttempts++;

        if (_failedAttempts <= FreeAttempts)
            return;

        // 6회째 실패 → exponent 0 → 30초, 이후 실패마다 2배, 5분에서 상한
        var exponent = Math.Min(_failedAttempts - FreeAttempts - 1, 16);
        var seconds = Math.Min(BaseLockout.TotalSeconds * Math.Pow(2, exponent), MaxLockout.TotalSeconds);

        _lockedOutUntilUtc = _utcNow().AddSeconds(seconds);
    }

    private void Reset()
    {
        _failedAttempts = 0;
        _lockedOutUntilUtc = DateTime.MinValue;
    }
}
```

- [ ] **Step 4: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~PasswordGateTests"
```

기대 결과: **11개 테스트 모두 PASS.**

- [ ] **Step 5: 커밋**

```powershell
git add GameTimerPro/Services/PasswordGate.cs Tests/GameTimerPro.Tests/PasswordGateTests.cs
git commit -m "feat: 비밀번호 검증과 지수 백오프를 담당하는 PasswordGate 추가"
```

---

## Task 3: MainViewModel 의존성 주입 이음새

**Files:**
- Create: `GameTimerPro/Services/IPasswordPrompt.cs`
- Create: `GameTimerPro/Services/IUiDispatcher.cs`
- Create: `GameTimerPro/Data/ISettingsRepository.cs`
- Modify: `GameTimerPro/Data/SettingsRepository.cs:8` (인터페이스 구현 선언)
- Modify: `GameTimerPro/ViewModels/MainViewModel.cs:11-59`
- Create: `Tests/GameTimerPro.Tests/Fakes/FakePasswordPrompt.cs`
- Create: `Tests/GameTimerPro.Tests/Fakes/FakeSettingsRepository.cs`
- Test: `Tests/GameTimerPro.Tests/MainViewModelTests.cs`

**Interfaces:**
- Consumes: `PasswordGate` (Task 2)
- Produces:
  - `interface IPasswordPrompt { bool RequestVerification(string passwordHash, string? emergencyHash, string purpose); }`
  - `interface IUiDispatcher { void Invoke(Action action); }` + `sealed class WpfUiDispatcher : IUiDispatcher` + `sealed class ImmediateUiDispatcher : IUiDispatcher`
  - `interface ISettingsRepository { UserSettings LoadSettings(); void SaveSettings(UserSettings settings); }`
  - `MainViewModel(NotificationManager? notificationManager = null, IPasswordPrompt? passwordPrompt = null, ISettingsRepository? settingsRepository = null, IUiDispatcher? uiDispatcher = null, LockManager? lockManager = null)`

**배경:** 현재 `MainViewModel`은 생성자에서 `TimerManager`, `SettingsRepository`, `LockManager`를 직접 `new` 한다. 그래서 테스트가 `%AppData%`에 파일을 쓰고, `Application.Current.Dispatcher`가 null이라 타이머 틱에서 터진다. 이 태스크는 **동작을 바꾸지 않고 이음새만 만든다.** 실제 비밀번호 게이팅은 Task 4에서 붙인다.

- [ ] **Step 1: 인터페이스 3종 작성**

`GameTimerPro/Services/IPasswordPrompt.cs`

```csharp
namespace GameTimerPro.Services;

/// <summary>
/// 비밀번호 확인 UI에 대한 추상화.
/// ViewModel 은 이 인터페이스만 알고, 실제 창은 <see cref="DialogPasswordPrompt"/>가 띄운다.
/// </summary>
public interface IPasswordPrompt
{
    /// <summary>
    /// 비밀번호 확인 창을 표시하고 <b>검증에 성공한 경우에만</b> true 를 반환한다.
    /// 사용자가 취소했거나 검증에 실패하면 false.
    /// </summary>
    /// <param name="passwordHash">기본 비밀번호 해시.</param>
    /// <param name="emergencyHash">긴급 비밀번호 해시. 없으면 null.</param>
    /// <param name="purpose">"타이머 일시정지" 처럼 사용자에게 보여줄 작업 이름.</param>
    bool RequestVerification(string passwordHash, string? emergencyHash, string purpose);
}
```

`GameTimerPro/Services/IUiDispatcher.cs`

```csharp
using System;

namespace GameTimerPro.Services;

/// <summary>UI 스레드 마샬링 추상화. 테스트에서는 즉시 실행 구현을 주입한다.</summary>
public interface IUiDispatcher
{
    void Invoke(Action action);
}

/// <summary>WPF 애플리케이션 디스패처를 사용하는 실제 구현.</summary>
public sealed class WpfUiDispatcher : IUiDispatcher
{
    public void Invoke(Action action)
    {
        var app = System.Windows.Application.Current;

        if (app is null)
        {
            // 디스패처가 없는 환경(단위 테스트 등)에서는 현재 스레드에서 실행
            action();
            return;
        }

        app.Dispatcher.Invoke(action);
    }
}

/// <summary>호출 스레드에서 즉시 실행하는 구현. 단위 테스트 전용.</summary>
public sealed class ImmediateUiDispatcher : IUiDispatcher
{
    public void Invoke(Action action) => action();
}
```

`GameTimerPro/Data/ISettingsRepository.cs`

```csharp
using GameTimerPro.Models;

namespace GameTimerPro.Data;

/// <summary>사용자 설정 저장소 추상화.</summary>
public interface ISettingsRepository
{
    UserSettings LoadSettings();
    void SaveSettings(UserSettings settings);
}
```

- [ ] **Step 2: `SettingsRepository`가 인터페이스를 구현하도록 선언 변경**

`GameTimerPro/Data/SettingsRepository.cs:8`

```csharp
public class SettingsRepository : ISettingsRepository
```

(메서드 시그니처는 이미 일치하므로 본문 수정 불필요.)

- [ ] **Step 3: 테스트용 Fake 작성**

`Tests/GameTimerPro.Tests/Fakes/FakePasswordPrompt.cs`

```csharp
using System.Collections.Generic;
using GameTimerPro.Services;

namespace GameTimerPro.Tests.Fakes;

/// <summary>미리 정해둔 결과를 돌려주는 프롬프트. 호출 여부와 인자를 기록한다.</summary>
public sealed class FakePasswordPrompt : IPasswordPrompt
{
    private readonly bool _result;

    public FakePasswordPrompt(bool result) => _result = result;

    /// <summary>이 프롬프트가 호출된 횟수.</summary>
    public int CallCount { get; private set; }

    /// <summary>호출될 때마다 전달된 purpose 문자열.</summary>
    public List<string> Purposes { get; } = new();

    public bool RequestVerification(string passwordHash, string? emergencyHash, string purpose)
    {
        CallCount++;
        Purposes.Add(purpose);
        return _result;
    }
}
```

`Tests/GameTimerPro.Tests/Fakes/FakeSettingsRepository.cs`

```csharp
using GameTimerPro.Data;
using GameTimerPro.Models;

namespace GameTimerPro.Tests.Fakes;

/// <summary>메모리에만 저장하는 설정 저장소. 디스크를 건드리지 않는다.</summary>
public sealed class FakeSettingsRepository : ISettingsRepository
{
    private UserSettings _settings;

    public FakeSettingsRepository(UserSettings? settings = null)
        => _settings = settings ?? new UserSettings();

    public int SaveCount { get; private set; }

    public UserSettings LoadSettings() => _settings;

    public void SaveSettings(UserSettings settings)
    {
        _settings = settings;
        SaveCount++;
    }
}
```

- [ ] **Step 4: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/MainViewModelTests.cs`

```csharp
using GameTimerPro.Models;
using GameTimerPro.Services;
using GameTimerPro.Tests.Fakes;
using GameTimerPro.ViewModels;
using Xunit;

namespace GameTimerPro.Tests;

public class MainViewModelTests
{
    private static UserSettings SettingsWithPassword(string password = "부모1234") => new()
    {
        PasswordHash = PasswordManager.HashPassword(password),
        DefaultTimerMinutes = 60,
        LastUsedTimerMinutes = 60
    };

    private static MainViewModel CreateViewModel(
        UserSettings settings,
        IPasswordPrompt prompt,
        out FakeSettingsRepository repository)
    {
        repository = new FakeSettingsRepository(settings);

        return new MainViewModel(
            notificationManager: null,
            passwordPrompt: prompt,
            settingsRepository: repository,
            uiDispatcher: new ImmediateUiDispatcher());
    }

    [Fact]
    public void Constructor_LoadsSettingsFromInjectedRepository()
    {
        var settings = SettingsWithPassword();
        settings.LastUsedTimerMinutes = 45;

        var viewModel = CreateViewModel(settings, new FakePasswordPrompt(true), out _);

        Assert.Equal(45, viewModel.SelectedMinutes);
    }

    [Fact]
    public void Constructor_DoesNotTouchDiskWhenRepositoryInjected()
    {
        var repository = new FakeSettingsRepository(SettingsWithPassword());

        _ = new MainViewModel(
            notificationManager: null,
            passwordPrompt: new FakePasswordPrompt(true),
            settingsRepository: repository,
            uiDispatcher: new ImmediateUiDispatcher());

        // 생성만으로 저장이 일어나서는 안 된다
        Assert.Equal(0, repository.SaveCount);
    }
}
```

- [ ] **Step 5: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~MainViewModelTests"
```

기대 결과: **컴파일 오류** — `MainViewModel`에 해당 생성자가 없음.

- [ ] **Step 6: `MainViewModel` 생성자 교체**

`GameTimerPro/ViewModels/MainViewModel.cs`의 파일 상단(`using` 이후)부터 기존 생성자 두 개(`MainViewModel()` / `MainViewModel(NotificationManager)`)까지를 아래로 교체한다.

```csharp
public partial class MainViewModel : ObservableObject
{
    private readonly TimerManager _timerManager;
    private readonly NotificationManager? _notificationManager;
    private readonly ISettingsRepository _settingsRepository;
    private readonly LockManager _lockManager;
    private readonly IPasswordPrompt _passwordPrompt;
    private readonly IUiDispatcher _uiDispatcher;

    [ObservableProperty]
    private TimeSpan remainingTime;

    [ObservableProperty]
    private bool isTimerRunning;

    [ObservableProperty]
    private bool isTimerPaused;

    [ObservableProperty]
    private int selectedMinutes = 60;

    [ObservableProperty]
    private UserSettings settings = null!;

    public string RemainingTimeText =>
        $"{RemainingTime.Hours:00}:{RemainingTime.Minutes:00}:{RemainingTime.Seconds:00}";

    public event EventHandler? ScreenUnlocked;

    public MainViewModel(
        NotificationManager? notificationManager = null,
        IPasswordPrompt? passwordPrompt = null,
        ISettingsRepository? settingsRepository = null,
        IUiDispatcher? uiDispatcher = null,
        LockManager? lockManager = null)
    {
        _notificationManager = notificationManager;
        _passwordPrompt = passwordPrompt ?? new DialogPasswordPrompt();
        _settingsRepository = settingsRepository ?? new SettingsRepository();
        _uiDispatcher = uiDispatcher ?? new WpfUiDispatcher();
        _lockManager = lockManager ?? new LockManager();

        _timerManager = new TimerManager();

        Settings = _settingsRepository.LoadSettings();

        _timerManager.TimeUpdated += OnTimeUpdated;
        _timerManager.MinutesRemainingAlert += OnMinutesAlert;
        _timerManager.TimeExpired += OnTimeExpired;
        _lockManager.Unlocked += OnScreenUnlocked;

        SelectedMinutes = Settings.LastUsedTimerMinutes;
        RemainingTime = TimeSpan.Zero;
    }
```

이어서 파일 안의 `System.Windows.Application.Current.Dispatcher.Invoke(` 세 군데(`OnTimeUpdated`, `OnMinutesAlert`, `OnTimeExpired`)를 모두 `_uiDispatcher.Invoke(` 로 교체한다.

- [ ] **Step 7: `DialogPasswordPrompt` 임시 구현 작성**

Task 5에서 실제 창을 붙이기 전까지 컴파일을 통과시키기 위한 최소 구현이다. **Task 5에서 반드시 교체한다.**

`GameTimerPro/Services/DialogPasswordPrompt.cs`

```csharp
namespace GameTimerPro.Services;

/// <summary>
/// WPF 비밀번호 확인 창을 띄우는 <see cref="IPasswordPrompt"/> 구현.
/// </summary>
public sealed class DialogPasswordPrompt : IPasswordPrompt
{
    public bool RequestVerification(string passwordHash, string? emergencyHash, string purpose)
    {
        // Task 5 에서 PasswordDialog 와 연결한다.
        // 그때까지는 fail-closed 로 동작한다 (항상 거부).
        return false;
    }
}
```

- [ ] **Step 8: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~MainViewModelTests"
```

기대 결과: **2개 테스트 PASS.**

- [ ] **Step 9: 전체 빌드 확인**

```powershell
dotnet build
```

기대 결과: 빌드 성공. `App.xaml.cs:63`의 `new MainViewModel(notificationManager)`는 첫 번째 선택적 매개변수와 일치하므로 수정 없이 컴파일된다.

- [ ] **Step 10: 커밋**

```powershell
git add GameTimerPro/Services/IPasswordPrompt.cs GameTimerPro/Services/IUiDispatcher.cs `
        GameTimerPro/Services/DialogPasswordPrompt.cs GameTimerPro/Data/ISettingsRepository.cs `
        GameTimerPro/Data/SettingsRepository.cs GameTimerPro/ViewModels/MainViewModel.cs Tests/
git commit -m "refactor: MainViewModel 에 생성자 주입 이음새 도입"
```

---

## Task 4: MainViewModel 명령에 비밀번호 게이트 적용

**Files:**
- Modify: `GameTimerPro/ViewModels/MainViewModel.cs` (명령 전체)
- Test: `Tests/GameTimerPro.Tests/MainViewModelTests.cs` (테스트 추가)

**Interfaces:**
- Consumes: `IPasswordPrompt`, `ISettingsRepository`, `IUiDispatcher` (Task 3)
- Produces:
  - `MainViewModel.StartTimerCommand` — 비밀번호 불필요
  - `MainViewModel.PauseTimerCommand` — **비밀번호 필요**
  - `MainViewModel.ResumeTimerCommand` — 비밀번호 불필요
  - `MainViewModel.StopTimerCommand` — **비밀번호 필요**
  - `MainViewModel.ResetCommand` — **비밀번호 필요**
  - `MainViewModel.OpenSettingsCommand` — 비밀번호 불필요 (설정 창 내부에서 별도 확인)
  - `void MainViewModel.ResetAfterUnlock()` — 잠금 해제 직후 상태 초기화용. 비밀번호 불필요(방금 해제했으므로)
  - `void MainViewModel.SetTimerMinutes(int minutes)` — 입력값 반영만. 타이머를 시작하지 않는다

**설계 근거 — 무엇에 비밀번호가 필요한가:**

| 동작 | 자녀에게 유리한가 | 비밀번호 |
|---|---|---|
| 시작 | 아니오 (시간이 깎이기 시작) | 불필요 |
| 일시정지 | **예** (시간이 안 깎임) | **필요** |
| 재개 | 아니오 (다시 깎임) | 불필요 |
| 중지 | **예** (잠금 회피) | **필요** |
| 초기화 | **예** (시간 리셋) | **필요** |

- [ ] **Step 1: 실패하는 테스트 추가**

`Tests/GameTimerPro.Tests/MainViewModelTests.cs`의 클래스 안에 아래 테스트를 추가한다.

```csharp
    [Fact]
    public void PauseTimer_WhenPromptRejects_TimerKeepsRunning()
    {
        var prompt = new FakePasswordPrompt(result: false);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.PauseTimerCommand.Execute(null);

        Assert.Equal(1, prompt.CallCount);
        Assert.False(viewModel.IsTimerPaused);      // 일시정지되면 안 된다
        Assert.True(viewModel.IsTimerRunning);
    }

    [Fact]
    public void PauseTimer_WhenPromptAccepts_TimerPauses()
    {
        var prompt = new FakePasswordPrompt(result: true);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.PauseTimerCommand.Execute(null);

        Assert.Equal(1, prompt.CallCount);
        Assert.True(viewModel.IsTimerPaused);
    }

    [Fact]
    public void StopTimer_WhenPromptRejects_TimerKeepsRunning()
    {
        var prompt = new FakePasswordPrompt(result: false);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.StopTimerCommand.Execute(null);

        Assert.True(viewModel.IsTimerRunning);
    }

    [Fact]
    public void StopTimer_WhenPromptAccepts_TimerStops()
    {
        var prompt = new FakePasswordPrompt(result: true);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.StopTimerCommand.Execute(null);

        Assert.False(viewModel.IsTimerRunning);
        Assert.Equal(TimeSpan.Zero, viewModel.RemainingTime);
    }

    [Fact]
    public void ResetCommand_WhenPromptRejects_DoesNotReset()
    {
        var prompt = new FakePasswordPrompt(result: false);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.ResetCommand.Execute(null);

        Assert.True(viewModel.IsTimerRunning);
    }

    [Fact]
    public void PauseTimer_WhenNoPasswordConfigured_DoesNotEvenPrompt()
    {
        // fail-closed: 비밀번호가 없으면 보호 동작 자체를 허용하지 않는다
        var prompt = new FakePasswordPrompt(result: true);
        var settings = new UserSettings { PasswordHash = null };
        var viewModel = CreateViewModel(settings, prompt, out _);

        viewModel.IsTimerRunning = true;
        viewModel.PauseTimerCommand.Execute(null);

        Assert.Equal(0, prompt.CallCount);
        Assert.False(viewModel.IsTimerPaused);
    }

    [Fact]
    public void StartTimer_WhenNoPasswordConfigured_DoesNotStart()
    {
        var viewModel = CreateViewModel(new UserSettings { PasswordHash = null },
                                        new FakePasswordPrompt(true), out _);

        viewModel.StartTimerCommand.Execute(null);

        Assert.False(viewModel.IsTimerRunning);
    }

    [Fact]
    public void ResumeTimer_DoesNotRequirePassword()
    {
        var prompt = new FakePasswordPrompt(result: true);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.PauseTimerCommand.Execute(null);      // 여기서 1회 호출
        viewModel.ResumeTimerCommand.Execute(null);

        Assert.Equal(1, prompt.CallCount);              // 재개는 추가 호출 없음
        Assert.False(viewModel.IsTimerPaused);
    }

    [Fact]
    public void PauseTimer_PurposeIsShownToUser()
    {
        var prompt = new FakePasswordPrompt(result: false);
        var viewModel = CreateViewModel(SettingsWithPassword(), prompt, out _);

        viewModel.StartTimerCommand.Execute(null);
        viewModel.PauseTimerCommand.Execute(null);

        Assert.Contains("일시정지", prompt.Purposes[0]);
    }
```

파일 상단에 `using System;`이 없으면 추가한다.

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~MainViewModelTests"
```

기대 결과: **컴파일 오류** (`ResetCommand` 없음) 또는 게이팅 미적용으로 인한 FAIL.

- [ ] **Step 3: 명령 구현 교체**

`GameTimerPro/ViewModels/MainViewModel.cs`에서 생성자 이후의 모든 명령/메서드(`StartTimer`부터 `OnScreenUnlocked`까지)를 아래로 교체한다.

```csharp
    // ---------- 비밀번호 게이트 ----------

    /// <summary>
    /// 보호된 동작을 수행하기 전에 비밀번호 확인을 요구한다.
    /// 비밀번호가 설정되어 있지 않으면 프롬프트조차 띄우지 않고 거부한다(fail-closed).
    /// </summary>
    private bool RequirePassword(string purpose)
    {
        var hash = Settings.PasswordHash;

        if (string.IsNullOrWhiteSpace(hash))
            return false;

        return _passwordPrompt.RequestVerification(hash, Settings.EmergencyPasswordHash, purpose);
    }

    // ---------- 명령 ----------

    [RelayCommand]
    private void StartTimer()
    {
        if (string.IsNullOrWhiteSpace(Settings.PasswordHash))
        {
            System.Windows.MessageBox.Show(
                "먼저 비밀번호를 설정해주세요.",
                "비밀번호 필요",
                System.Windows.MessageBoxButton.OK,
                System.Windows.MessageBoxImage.Warning);
            return;
        }

        var customAlertMinutes = Settings.NotifyAtCustom ? Settings.CustomNotifyMinutes : 0;
        var duration = TimeSpan.FromMinutes(SelectedMinutes);

        _timerManager.StartTimer(duration, customAlertMinutes);

        IsTimerRunning = true;
        IsTimerPaused = false;

        Settings.LastUsedTimerMinutes = SelectedMinutes;
        _settingsRepository.SaveSettings(Settings);

        _notificationManager?.ShowTimerStarted(duration);
    }

    [RelayCommand(CanExecute = nameof(CanPauseTimer))]
    private void PauseTimer()
    {
        if (!RequirePassword("타이머 일시정지"))
            return;

        _timerManager.PauseTimer();
        IsTimerPaused = true;
        _notificationManager?.ShowTimerPaused();
    }

    private bool CanPauseTimer() => IsTimerRunning && !IsTimerPaused;

    [RelayCommand(CanExecute = nameof(CanResumeTimer))]
    private void ResumeTimer()
    {
        // 재개는 자녀에게 불리한 방향이므로 비밀번호를 요구하지 않는다
        _timerManager.ResumeTimer();
        IsTimerPaused = false;
        _notificationManager?.ShowTimerResumed();
    }

    private bool CanResumeTimer() => IsTimerRunning && IsTimerPaused;

    [RelayCommand(CanExecute = nameof(CanStopTimer))]
    private void StopTimer()
    {
        if (!RequirePassword("타이머 중지"))
            return;

        StopTimerInternal();
        _notificationManager?.ShowTimerStopped();
    }

    private bool CanStopTimer() => IsTimerRunning;

    [RelayCommand]
    private void Reset()
    {
        if (!RequirePassword("타이머 초기화"))
            return;

        StopTimerInternal();
        SelectedMinutes = Settings.DefaultTimerMinutes;
    }

    [RelayCommand]
    private void OpenSettings()
    {
        var settingsWindow = new Views.SettingsWindow();

        if (settingsWindow.ShowDialog() == true)
            Settings = _settingsRepository.LoadSettings();
    }

    // ---------- View 에서 호출하는 비보호 동작 ----------

    /// <summary>
    /// 프리셋 버튼/입력창에서 선택한 시간을 반영한다. 타이머를 시작하지는 않는다.
    /// </summary>
    public void SetTimerMinutes(int minutes)
    {
        SelectedMinutes = minutes;

        if (!IsTimerRunning)
        {
            RemainingTime = TimeSpan.FromMinutes(minutes);
            OnPropertyChanged(nameof(RemainingTimeText));
        }
    }

    /// <summary>
    /// 잠금이 해제된 직후 타이머 상태를 초기화한다.
    /// 방금 비밀번호로 해제했으므로 추가 확인을 요구하지 않는다.
    /// </summary>
    public void ResetAfterUnlock()
    {
        StopTimerInternal();
        SelectedMinutes = Settings.DefaultTimerMinutes;
    }

    private void StopTimerInternal()
    {
        _timerManager.StopTimer();
        IsTimerRunning = false;
        IsTimerPaused = false;
        RemainingTime = TimeSpan.Zero;
        OnPropertyChanged(nameof(RemainingTimeText));
    }

    // ---------- 타이머 이벤트 ----------

    private void OnTimeUpdated(object? sender, TimeSpan remaining)
    {
        _uiDispatcher.Invoke(() =>
        {
            RemainingTime = remaining;
            OnPropertyChanged(nameof(RemainingTimeText));
        });
    }

    private void OnMinutesAlert(object? sender, int minutes)
    {
        if (minutes == 10 && !Settings.NotifyAt10Min)
            return;

        if (minutes != 10 && !Settings.NotifyAtCustom)
            return;

        _uiDispatcher.Invoke(() =>
        {
            if (minutes == 10)
                _notificationManager?.Show10MinuteAlert();
            else
                _notificationManager?.ShowCustomAlert(minutes);
        });
    }

    private void OnTimeExpired(object? sender, EventArgs e)
    {
        _uiDispatcher.Invoke(() =>
        {
            IsTimerRunning = false;
            IsTimerPaused = false;

            _lockManager.LockScreen(Settings.PasswordHash, Settings.LockScreenMessage);
            _notificationManager?.ShowScreenLocked();
        });
    }

    partial void OnIsTimerRunningChanged(bool value) => CommandManager.InvalidateRequerySuggested();

    partial void OnIsTimerPausedChanged(bool value) => CommandManager.InvalidateRequerySuggested();

    private void OnScreenUnlocked(object? sender, EventArgs e)
        => ScreenUnlocked?.Invoke(this, EventArgs.Empty);
}
```

> **주의:** `SetTimer(string)` / `SetTimer(int)` / `StopTimerFromExternal()` / `PauseTimerFromExternal()` / `ResumeTimerFromExternal()` 다섯 개 멤버는 **완전히 삭제한다.** 이들이 P0-1의 우회 경로였다.

- [ ] **Step 4: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~MainViewModelTests"
```

기대 결과: **11개 테스트 모두 PASS.**

- [ ] **Step 5: 커밋**

```powershell
git add GameTimerPro/ViewModels/MainViewModel.cs Tests/GameTimerPro.Tests/MainViewModelTests.cs
git commit -m "fix: 일시정지/중지/초기화에 실제 비밀번호 검증 적용 (P0-1)"
```

---

## Task 5: PasswordDialog 실제 검증 + MainWindow Command 전환

**Files:**
- Modify: `GameTimerPro/Views/PasswordDialog.xaml.cs` (전체 교체)
- Modify: `GameTimerPro/Views/PasswordDialog.xaml:50-55` (안내 문구를 이름 있는 요소로)
- Modify: `GameTimerPro/Services/DialogPasswordPrompt.cs` (전체 교체)
- Modify: `GameTimerPro/MainWindow.xaml:166,188,210,232,285,315,345`
- Modify: `GameTimerPro/MainWindow.xaml.cs` (전체 교체)

**Interfaces:**
- Consumes: `PasswordGate` (Task 2), `IPasswordPrompt` (Task 3), `MainViewModel.SetTimerMinutes(int)` / `ResetAfterUnlock()` / 각 Command (Task 4)
- Produces:
  - `PasswordDialog(PasswordGate gate, string purpose)` — 검증에 성공했을 때만 `DialogResult = true`
  - `PasswordDialog.UsedEmergencyPassword { get; }` — 긴급 비밀번호로 통과했는지

**배경:** P0-1의 마지막 조각이다. Task 4에서 ViewModel은 이미 안전해졌지만, `MainWindow.xaml`이 `Click` 핸들러를 쓰는 한 그 경로가 실행되지 않는다.

- [ ] **Step 1: `PasswordDialog.xaml` 안내 문구에 이름 부여**

`GameTimerPro/Views/PasswordDialog.xaml:50-55`의 `TextBlock`을 아래로 교체한다.

```xml
            <TextBlock Grid.Row="2"
                       x:Name="PurposeText"
                       Text="계속하려면 비밀번호를 입력하세요"
                       FontSize="12"
                       HorizontalAlignment="Center"
                       Foreground="#7F8C8D"
                       Margin="0,0,0,20"/>
```

- [ ] **Step 2: `PasswordDialog.xaml.cs` 전체 교체**

```csharp
using System.Windows;
using GameTimerPro.Services;

namespace GameTimerPro.Views;

/// <summary>
/// 비밀번호 확인 대화상자.
/// 검증은 <see cref="PasswordGate"/>가 수행하며 이 창은 결과를 표시만 한다.
/// </summary>
public partial class PasswordDialog : Window
{
    private readonly PasswordGate _gate;

    /// <summary>긴급 비밀번호로 통과했는지 여부. 호출자가 로그에 남긴다.</summary>
    public bool UsedEmergencyPassword { get; private set; }

    public PasswordDialog(PasswordGate gate, string purpose)
    {
        InitializeComponent();

        _gate = gate ?? throw new System.ArgumentNullException(nameof(gate));

        PurposeText.Text = $"{purpose}을(를) 계속하려면 비밀번호를 입력하세요";
        Loaded += (_, _) => PasswordInput.Focus();
    }

    private void OkButton_Click(object sender, RoutedEventArgs e) => TryVerify();

    private void TryVerify()
    {
        if (_gate.IsLockedOut)
        {
            ShowLockoutMessage();
            return;
        }

        var result = _gate.TryUnlock(PasswordInput.Password);

        switch (result)
        {
            case UnlockResult.Success:
                UsedEmergencyPassword = false;
                DialogResult = true;
                Close();
                break;

            case UnlockResult.EmergencySuccess:
                UsedEmergencyPassword = true;
                DialogResult = true;
                Close();
                break;

            case UnlockResult.LockedOut:
                ShowLockoutMessage();
                break;

            default:
                PasswordInput.Clear();
                PasswordInput.Focus();

                ErrorMessage.Text = _gate.IsLockedOut
                    ? LockoutMessage()
                    : $"비밀번호가 올바르지 않습니다. (실패 {_gate.FailedAttempts}회)";
                break;
        }
    }

    private void ShowLockoutMessage()
    {
        PasswordInput.Clear();
        ErrorMessage.Text = LockoutMessage();
    }

    private string LockoutMessage()
        => $"연속 실패로 {(int)System.Math.Ceiling(_gate.RemainingLockout.TotalSeconds)}초 후에 다시 시도할 수 있습니다.";

    private void CancelButton_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = false;
        Close();
    }

    private void PasswordInput_KeyDown(object sender, System.Windows.Input.KeyEventArgs e)
    {
        if (e.Key == System.Windows.Input.Key.Enter)
            TryVerify();
    }
}
```

- [ ] **Step 3: `DialogPasswordPrompt.cs` 전체 교체**

```csharp
using System;
using System.Collections.Generic;
using System.Windows;
using GameTimerPro.Views;

namespace GameTimerPro.Services;

/// <summary>
/// WPF 비밀번호 확인 창을 띄우는 <see cref="IPasswordPrompt"/> 구현.
/// 해시별로 <see cref="PasswordGate"/>를 재사용해, 창을 닫았다 다시 열어도
/// 실패 횟수와 백오프가 초기화되지 않도록 한다.
/// </summary>
public sealed class DialogPasswordPrompt : IPasswordPrompt
{
    private readonly Dictionary<string, PasswordGate> _gates = new(StringComparer.Ordinal);

    public bool RequestVerification(string passwordHash, string? emergencyHash, string purpose)
    {
        if (string.IsNullOrWhiteSpace(passwordHash))
            return false;   // fail-closed

        var gate = GetOrCreateGate(passwordHash, emergencyHash);

        var dialog = new PasswordDialog(gate, purpose)
        {
            Owner = Application.Current?.MainWindow
        };

        return dialog.ShowDialog() == true;
    }

    private PasswordGate GetOrCreateGate(string passwordHash, string? emergencyHash)
    {
        if (_gates.TryGetValue(passwordHash, out var existing))
            return existing;

        var gate = new PasswordGate(passwordHash, emergencyHash);
        _gates[passwordHash] = gate;

        return gate;
    }
}
```

- [ ] **Step 4: `MainWindow.xaml` 버튼을 Command 바인딩으로 전환**

아래 7개 속성을 각각 교체한다. 나머지 `Button.Style` 블록은 그대로 둔다.

| 줄 | 기존 | 변경 후 |
|---|---|---|
| 166 | `Click="QuickSet30_Click"` | `Command="{Binding SetPresetCommand}" CommandParameter="30"` |
| 188 | `Click="QuickSet60_Click"` | `Command="{Binding SetPresetCommand}" CommandParameter="60"` |
| 210 | `Click="QuickSet120_Click"` | `Command="{Binding SetPresetCommand}" CommandParameter="120"` |
| 232 | `Click="QuickSet180_Click"` | `Command="{Binding SetPresetCommand}" CommandParameter="180"` |
| 285-286 | `Click="StartButton_Click"` | `Click="StartButton_Click"` (유지 — 입력창 값 파싱이 필요) |
| 315-316 | `Click="PauseButton_Click" IsEnabled="False"` | `Command="{Binding PauseTimerCommand}"` |
| 345-346 | `Click="ResetButton_Click"` | `Command="{Binding ResetCommand}"` |

- [ ] **Step 5: `MainViewModel`에 프리셋 명령 추가**

`GameTimerPro/ViewModels/MainViewModel.cs`의 `SetTimerMinutes` 메서드 바로 위에 추가한다.

```csharp
    [RelayCommand]
    private void SetPreset(string minutes)
    {
        if (int.TryParse(minutes, out var value))
            SetTimerMinutes(value);
    }
```

- [ ] **Step 6: `MainWindow.xaml.cs` 전체 교체**

버튼 상태 관리를 전부 걷어내고, 코드비하인드는 **입력 검증과 표시 갱신만** 담당한다.

```csharp
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Input;
using GameTimerPro.ViewModels;
using GameTimerPro.Views;
using MessageBox = System.Windows.MessageBox;

namespace GameTimerPro;

public partial class MainWindow : Window
{
    private const int MaxTotalMinutes = 720;   // 12시간

    private MainViewModel? ViewModel => DataContext as MainViewModel;

    public MainWindow()
    {
        InitializeComponent();
        Loaded += MainWindow_Loaded;
    }

    private void MainWindow_Loaded(object sender, RoutedEventArgs e)
    {
        if (ViewModel is null)
            return;

        ApplyMinutesToInputs(ViewModel.Settings.DefaultTimerMinutes);
        ViewModel.ScreenUnlocked += ViewModel_ScreenUnlocked;
        ViewModel.PropertyChanged += ViewModel_PropertyChanged;
    }

    private void ViewModel_PropertyChanged(object? sender, System.ComponentModel.PropertyChangedEventArgs e)
    {
        // 프리셋 버튼으로 SelectedMinutes 가 바뀌면 입력창에도 반영한다
        if (e.PropertyName == nameof(MainViewModel.SelectedMinutes) && ViewModel is not null)
            Dispatcher.Invoke(() => ApplyMinutesToInputs(ViewModel.SelectedMinutes));
    }

    private void ViewModel_ScreenUnlocked(object? sender, System.EventArgs e)
    {
        Dispatcher.Invoke(() =>
        {
            ViewModel?.ResetAfterUnlock();

            if (ViewModel is not null)
                ApplyMinutesToInputs(ViewModel.Settings.DefaultTimerMinutes);
        });
    }

    private void ApplyMinutesToInputs(int totalMinutes)
    {
        HoursInput.Text = (totalMinutes / 60).ToString();
        MinutesInput.Text = (totalMinutes % 60).ToString();
    }

    private void NumberValidation_PreviewTextInput(object sender, TextCompositionEventArgs e)
        => e.Handled = Regex.IsMatch(e.Text, "[^0-9]+");

    private void HoursInput_LostFocus(object sender, RoutedEventArgs e)
        => HoursInput.Text = Clamp(HoursInput.Text, 0, 12, "시간은 최대 12시간까지 설정 가능합니다.");

    private void MinutesInput_LostFocus(object sender, RoutedEventArgs e)
        => MinutesInput.Text = Clamp(MinutesInput.Text, 0, 59, "분은 0~59 사이의 값을 입력해주세요.");

    private static string Clamp(string text, int min, int max, string overflowMessage)
    {
        if (!int.TryParse(text, out var value))
            return min.ToString();

        if (value < min)
            return min.ToString();

        if (value > max)
        {
            MessageBox.Show(overflowMessage, "입력 오류", MessageBoxButton.OK, MessageBoxImage.Warning);
            return max.ToString();
        }

        return value.ToString();
    }

    private void StartButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel is null)
            return;

        // 일시정지 상태면 재개 (재개는 비밀번호 불필요)
        if (ViewModel.IsTimerPaused)
        {
            ViewModel.ResumeTimerCommand.Execute(null);
            return;
        }

        if (!int.TryParse(HoursInput.Text, out var hours)) hours = 0;
        if (!int.TryParse(MinutesInput.Text, out var minutes)) minutes = 0;

        var totalMinutes = hours * 60 + minutes;

        if (totalMinutes <= 0)
        {
            MessageBox.Show("시간을 1분 이상 설정해주세요.", "알림", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (totalMinutes > MaxTotalMinutes)
        {
            MessageBox.Show("최대 12시간까지 설정 가능합니다.", "알림", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        ViewModel.SetTimerMinutes(totalMinutes);
        ViewModel.StartTimerCommand.Execute(null);
    }

    private void Exit_Click(object sender, RoutedEventArgs e)
    {
        // 타이머 실행 중 종료는 잠금 회피 경로이므로 비밀번호를 요구한다
        if (ViewModel is not null && ViewModel.IsTimerRunning)
        {
            if (!ViewModel.RequestExitPermission())
                return;
        }

        System.Windows.Application.Current.Shutdown();
    }

    private void About_Click(object sender, RoutedEventArgs e)
        => new AboutWindow { Owner = this }.ShowDialog();
}
```

- [ ] **Step 7: `MainViewModel.RequestExitPermission()` 추가**

`RequirePassword` 메서드 바로 아래에 추가한다.

```csharp
    /// <summary>
    /// 타이머 실행 중 프로그램 종료를 허용할지 확인한다.
    /// 종료는 잠금 회피 경로이므로 비밀번호가 필요하다.
    /// </summary>
    public bool RequestExitPermission() => RequirePassword("프로그램 종료");
```

- [ ] **Step 8: 빌드 및 전체 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, 전체 테스트 PASS. 빌드 오류가 나면 `MainWindow.xaml`에 아직 `QuickSet30_Click` 등 삭제된 핸들러 참조가 남아 있는 것이다.

- [ ] **Step 9: 수동 검증 (필수 — 이 태스크의 핵심)**

```powershell
dotnet run --project GameTimerPro
```

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 설정 → 비밀번호를 `테스트1234`로 설정 | "비밀번호가 설정되었습니다" |
| 2 | 1분 타이머 시작 → 일시정지 클릭 → **`1` 입력 후 확인** | ❌ "비밀번호가 올바르지 않습니다. (실패 1회)" — **창이 닫히지 않고 타이머도 계속 실행** |
| 3 | 같은 창에 `테스트1234` 입력 | ✅ 창이 닫히고 타이머 일시정지 |
| 4 | 재개 → 초기화 클릭 → `1` 입력 | ❌ 거부, 타이머 유지 |
| 5 | 일시정지 창에서 틀린 비번 6회 연속 입력 | 6회째에 "연속 실패로 30초 후에 다시 시도할 수 있습니다." |
| 6 | 위 상태에서 **정답** 입력 | ❌ 여전히 거부 (백오프 동작 확인) |
| 7 | 타이머 실행 중 메뉴 → 종료 | 비밀번호 확인 창이 뜸 |

**2번에서 창이 닫히면 이 태스크는 실패다.** 다시 확인할 것.

- [ ] **Step 10: 커밋**

```powershell
git add GameTimerPro/Views/PasswordDialog.xaml GameTimerPro/Views/PasswordDialog.xaml.cs `
        GameTimerPro/Services/DialogPasswordPrompt.cs GameTimerPro/MainWindow.xaml `
        GameTimerPro/MainWindow.xaml.cs GameTimerPro/ViewModels/MainViewModel.cs
git commit -m "fix: PasswordDialog 실제 검증 연결 및 MainWindow Command 전환 (P0-1 종결)"
```

---

## Task 6: LockScreen에 PasswordGate 적용

**Files:**
- Modify: `GameTimerPro/Views/LockScreen.xaml.cs` (전체 교체)
- Modify: `GameTimerPro/Services/LockManager.cs:27-56, 105` (게이트 생성 및 전달)

**Interfaces:**
- Consumes: `PasswordGate` (Task 2)
- Produces:
  - `LockScreen(PasswordGate gate, string? customMessage)`
  - `LockScreen.EmergencyUnlockUsed { get; }`
  - `LockManager.LockScreen(string? passwordHash, string? customMessage, string? emergencyHash = null)`

**배경:** P1-3 해결. 현재 잠금 화면은 5회를 넘겨도 지연 없이 무제한 시도가 가능하다. `#if DEBUG` F12 강제 해제도 Release에서만 제거되므로 그대로 두되, 백오프를 붙인다.

- [ ] **Step 1: `LockScreen.xaml.cs` 전체 교체**

```csharp
using System;
using System.Windows;
using System.Windows.Threading;
using GameTimerPro.Services;

namespace GameTimerPro.Views;

public partial class LockScreen : Window
{
    private readonly PasswordGate _gate;
    private readonly DispatcherTimer _lockoutTicker;

    public event EventHandler? UnlockSuccessful;

    /// <summary>긴급 비밀번호로 해제되었는지 여부.</summary>
    public bool EmergencyUnlockUsed { get; private set; }

    public int FailedAttempts => _gate.FailedAttempts;

    public LockScreen(PasswordGate gate, string? customMessage = null)
    {
        InitializeComponent();

        _gate = gate ?? throw new ArgumentNullException(nameof(gate));

        if (!string.IsNullOrEmpty(customMessage))
            MainMessage.Text = customMessage;

        TimeInfo.Text = $"잠금 시간: {DateTime.Now:yyyy-MM-dd HH:mm:ss}";
        Loaded += (_, _) => PasswordInput.Focus();

        // 잠금 대기 남은 시간을 1초마다 갱신한다
        _lockoutTicker = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
        _lockoutTicker.Tick += (_, _) => UpdateLockoutDisplay();
        _lockoutTicker.Start();

        Closing += (_, e) =>
        {
            if (DialogResult != true)
                e.Cancel = true;      // 비밀번호 없이는 닫을 수 없다
            else
                _lockoutTicker.Stop();
        };
    }

    private void UnlockButton_Click(object sender, RoutedEventArgs e) => TryUnlock();

    private void TryUnlock()
    {
        if (_gate.IsLockedOut)
        {
            UpdateLockoutDisplay();
            return;
        }

        var password = PasswordInput.Password;

        if (string.IsNullOrWhiteSpace(password))
        {
            ErrorMessage.Text = "비밀번호를 입력해주세요.";
            return;
        }

        var result = _gate.TryUnlock(password);

        switch (result)
        {
            case UnlockResult.Success:
            case UnlockResult.EmergencySuccess:
                EmergencyUnlockUsed = result == UnlockResult.EmergencySuccess;

                ErrorMessage.Foreground = System.Windows.Media.Brushes.Green;
                ErrorMessage.Text = "잠금 해제 중...";

                _lockoutTicker.Stop();
                DialogResult = true;
                UnlockSuccessful?.Invoke(this, EventArgs.Empty);
                Close();
                break;

            case UnlockResult.LockedOut:
                UpdateLockoutDisplay();
                break;

            default:
                PasswordInput.Clear();
                PasswordInput.Focus();
                FailedAttemptsInfo.Text = $"실패 횟수: {_gate.FailedAttempts}회";

                if (_gate.IsLockedOut)
                    UpdateLockoutDisplay();
                else
                    ErrorMessage.Text =
                        $"비밀번호가 올바르지 않습니다. ({PasswordGate.FreeAttempts - _gate.FailedAttempts}회 남음)";
                break;
        }
    }

    private void UpdateLockoutDisplay()
    {
        if (!_gate.IsLockedOut)
        {
            if (ErrorMessage.Text.StartsWith("연속 실패", StringComparison.Ordinal))
                ErrorMessage.Text = "이제 다시 시도할 수 있습니다.";

            return;
        }

        var seconds = (int)Math.Ceiling(_gate.RemainingLockout.TotalSeconds);
        ErrorMessage.Text = $"연속 실패로 {seconds}초 후에 다시 시도할 수 있습니다.";
    }

    private void PasswordInput_PasswordChanged(object sender, RoutedEventArgs e)
    {
        if (_gate.IsLockedOut)
            return;

        if (!string.IsNullOrEmpty(ErrorMessage.Text) && !ErrorMessage.Text.Contains("실패 횟수"))
            ErrorMessage.Text = string.Empty;
    }

    private void Window_KeyDown(object sender, System.Windows.Input.KeyEventArgs e)
    {
        if (e.Key == System.Windows.Input.Key.Enter)
            TryUnlock();

#if DEBUG
        // 디버그 빌드 한정 강제 해제. Release 빌드에는 포함되지 않는다.
        if (e.Key == System.Windows.Input.Key.F12)
        {
            DialogResult = true;
            Close();
        }
#endif
    }
}
```

- [ ] **Step 2: `LockManager`가 게이트를 만들어 전달하도록 수정**

`GameTimerPro/Services/LockManager.cs`에서 필드와 `LockScreen` 메서드 시그니처, `CreateLockWindows`를 수정한다.

필드 부분(`_passwordHash` 아래)에 추가:

```csharp
    private string? _emergencyHash;
    private PasswordGate? _gate;
```

`LockScreen` 메서드 시그니처와 도입부:

```csharp
    public void LockScreen(string? passwordHash, string? customMessage = null, string? emergencyHash = null)
    {
        if (_isLocked)
            return;

        _passwordHash = passwordHash;
        _customMessage = customMessage;
        _emergencyHash = emergencyHash;

        // 해시가 없으면 게이트를 만들 수 없다. 이 경우 잠그지 않고 즉시 알린다.
        if (string.IsNullOrWhiteSpace(passwordHash))
        {
            System.Windows.MessageBox.Show(
                "비밀번호가 설정되지 않아 잠금 기능을 사용할 수 없습니다.\n설정에서 비밀번호를 먼저 지정해주세요.",
                "잠금 실패",
                MessageBoxButton.OK,
                MessageBoxImage.Warning);
            return;
        }

        _gate = new PasswordGate(passwordHash, emergencyHash);
        // ... 이하 기존 try 블록 유지
```

`CreateLockWindows` 안의 해시 검사 블록(`if (string.IsNullOrEmpty(_passwordHash)) { ... return; }`)은 위로 옮겼으므로 **삭제**하고, 창 생성만 남긴다.

```csharp
            var lockScreen = new Views.LockScreen(_gate!, _customMessage);
```

- [ ] **Step 3: `MainViewModel.OnTimeExpired`에서 긴급 해시 전달**

```csharp
            _lockManager.LockScreen(
                Settings.PasswordHash,
                Settings.LockScreenMessage,
                Settings.EmergencyPasswordHash);
```

- [ ] **Step 4: 빌드 및 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, 전체 테스트 PASS.

- [ ] **Step 5: 수동 검증**

```powershell
dotnet run --project GameTimerPro -c Release
```

Release 빌드로 실행해야 F12 우회가 없다.

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 비밀번호 설정 후 1분 타이머 시작, 만료 대기 | 잠금 화면 표시 |
| 2 | 틀린 비번 5회 입력 | "5회 남음" → "1회 남음" 순으로 감소 |
| 3 | 6회째 틀린 비번 | "연속 실패로 30초 후에 다시 시도할 수 있습니다." 표시, 숫자가 매초 감소 |
| 4 | 대기 중 정답 입력 | 거부됨 |
| 5 | 30초 경과 후 정답 입력 | 잠금 해제 |

- [ ] **Step 6: 커밋**

```powershell
git add GameTimerPro/Views/LockScreen.xaml.cs GameTimerPro/Services/LockManager.cs `
        GameTimerPro/ViewModels/MainViewModel.cs
git commit -m "fix: 잠금 화면에 지수 백오프 적용 (P1-3)"
```

---

## Task 7: 전 모니터 잠금

**Files:**
- Create: `GameTimerPro/Services/LockWindowLayout.cs`
- Test: `Tests/GameTimerPro.Tests/LockWindowLayoutTests.cs`
- Create: `GameTimerPro/Helpers/WindowsApiHelper.cs`
- Create: `GameTimerPro/Views/BlockerWindow.xaml`
- Create: `GameTimerPro/Views/BlockerWindow.xaml.cs`
- Modify: `GameTimerPro/Services/LockManager.cs` (`CreateLockWindows`, `CloseLockWindows`)

**Interfaces:**
- Consumes: `PasswordGate` (Task 2), `LockManager` 구조 (Task 6)
- Produces:
  - `readonly record struct ScreenInfo(int Left, int Top, int Width, int Height, bool IsPrimary)`
  - `readonly record struct LockWindowPlacement(int Left, int Top, int Width, int Height, bool ShowsPasswordUi)`
  - `static IReadOnlyList<LockWindowPlacement> LockWindowLayout.Compute(IReadOnlyList<ScreenInfo> screens)`
  - `static void WindowsApiHelper.SetWindowBounds(IntPtr hwnd, int left, int top, int width, int height)`
  - `static IntPtr WindowsApiHelper.GetForegroundWindow()`

**배경:** P0-4 해결. 물리 픽셀 좌표를 WPF의 DIP로 변환하는 대신 `SetWindowPos`를 써서 DPI 계산을 회피한다.

- [ ] **Step 1: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/LockWindowLayoutTests.cs`

```csharp
using System.Collections.Generic;
using System.Linq;
using GameTimerPro.Services;
using Xunit;

namespace GameTimerPro.Tests;

public class LockWindowLayoutTests
{
    [Fact]
    public void Compute_SingleScreen_ProducesOnePlacementWithPasswordUi()
    {
        var screens = new List<ScreenInfo>
        {
            new(0, 0, 1920, 1080, IsPrimary: true)
        };

        var placements = LockWindowLayout.Compute(screens);

        Assert.Single(placements);
        Assert.True(placements[0].ShowsPasswordUi);
        Assert.Equal(1920, placements[0].Width);
    }

    [Fact]
    public void Compute_ThreeScreens_CoversAllAndShowsPasswordUiExactlyOnce()
    {
        var screens = new List<ScreenInfo>
        {
            new(-1920, 0, 1920, 1080, IsPrimary: false),
            new(0, 0, 2560, 1440, IsPrimary: true),
            new(2560, 0, 1920, 1080, IsPrimary: false)
        };

        var placements = LockWindowLayout.Compute(screens);

        Assert.Equal(3, placements.Count);
        Assert.Single(placements.Where(p => p.ShowsPasswordUi));
        Assert.Equal(2560, placements.Single(p => p.ShowsPasswordUi).Width);
    }

    [Fact]
    public void Compute_NoPrimaryFlagged_PromotesFirstScreen()
    {
        // fail-safe: 주 모니터를 못 찾아도 비밀번호 입력 UI 는 반드시 하나 존재해야 한다
        var screens = new List<ScreenInfo>
        {
            new(0, 0, 1920, 1080, IsPrimary: false),
            new(1920, 0, 1920, 1080, IsPrimary: false)
        };

        var placements = LockWindowLayout.Compute(screens);

        Assert.Equal(2, placements.Count);
        Assert.True(placements[0].ShowsPasswordUi);
        Assert.False(placements[1].ShowsPasswordUi);
    }

    [Fact]
    public void Compute_MultiplePrimaryFlagged_KeepsOnlyFirst()
    {
        var screens = new List<ScreenInfo>
        {
            new(0, 0, 1920, 1080, IsPrimary: true),
            new(1920, 0, 1920, 1080, IsPrimary: true)
        };

        var placements = LockWindowLayout.Compute(screens);

        Assert.Single(placements.Where(p => p.ShowsPasswordUi));
    }

    [Fact]
    public void Compute_EmptyScreenList_ReturnsEmpty()
    {
        var placements = LockWindowLayout.Compute(new List<ScreenInfo>());

        Assert.Empty(placements);
    }

    [Fact]
    public void Compute_PreservesNegativeCoordinates()
    {
        // 왼쪽에 배치된 보조 모니터는 음수 좌표를 갖는다
        var screens = new List<ScreenInfo>
        {
            new(0, 0, 1920, 1080, IsPrimary: true),
            new(-1920, -200, 1920, 1080, IsPrimary: false)
        };

        var placements = LockWindowLayout.Compute(screens);

        Assert.Equal(-1920, placements[1].Left);
        Assert.Equal(-200, placements[1].Top);
    }
}
```

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~LockWindowLayoutTests"
```

기대 결과: **컴파일 오류** — `ScreenInfo`, `LockWindowPlacement`, `LockWindowLayout` 없음.

- [ ] **Step 3: 구현 작성**

`GameTimerPro/Services/LockWindowLayout.cs`

```csharp
using System.Collections.Generic;

namespace GameTimerPro.Services;

/// <summary>물리 픽셀 단위의 모니터 정보.</summary>
public readonly record struct ScreenInfo(int Left, int Top, int Width, int Height, bool IsPrimary);

/// <summary>잠금 창 하나의 배치. 좌표는 물리 픽셀.</summary>
public readonly record struct LockWindowPlacement(
    int Left,
    int Top,
    int Width,
    int Height,
    bool ShowsPasswordUi);

/// <summary>
/// 모니터 목록으로부터 잠금 창 배치를 계산한다.
/// 비밀번호 입력 UI 는 정확히 하나의 창에만 표시한다.
/// </summary>
public static class LockWindowLayout
{
    public static IReadOnlyList<LockWindowPlacement> Compute(IReadOnlyList<ScreenInfo> screens)
    {
        var placements = new List<LockWindowPlacement>(screens.Count);

        if (screens.Count == 0)
            return placements;

        // 주 모니터 인덱스를 찾는다. 없으면 첫 번째를 승격시킨다(fail-safe).
        var primaryIndex = 0;

        for (var i = 0; i < screens.Count; i++)
        {
            if (screens[i].IsPrimary)
            {
                primaryIndex = i;
                break;
            }
        }

        for (var i = 0; i < screens.Count; i++)
        {
            var screen = screens[i];

            placements.Add(new LockWindowPlacement(
                screen.Left,
                screen.Top,
                screen.Width,
                screen.Height,
                ShowsPasswordUi: i == primaryIndex));
        }

        return placements;
    }
}
```

- [ ] **Step 4: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~LockWindowLayoutTests"
```

기대 결과: **6개 테스트 모두 PASS.**

- [ ] **Step 5: Win32 헬퍼 작성**

`GameTimerPro/Helpers/WindowsApiHelper.cs`

```csharp
using System;
using System.Runtime.InteropServices;

namespace GameTimerPro.Helpers;

/// <summary>창 배치와 포그라운드 조회를 위한 Win32 래퍼.</summary>
public static class WindowsApiHelper
{
    private const uint SWP_NOZORDER = 0x0004;
    private const uint SWP_NOACTIVATE = 0x0010;
    private const uint SWP_SHOWWINDOW = 0x0040;

    [DllImport("user32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetWindowPos(IntPtr hWnd, IntPtr hWndInsertAfter,
        int X, int Y, int cx, int cy, uint uFlags);

    [DllImport("user32.dll")]
    private static extern IntPtr GetForegroundWindow();

    /// <summary>
    /// 창을 물리 픽셀 좌표에 배치한다.
    /// WPF 의 Left/Top/Width/Height 는 DIP 단위라 다중 DPI 환경에서 어긋나므로
    /// 잠금 창 배치는 반드시 이 메서드를 사용한다.
    /// </summary>
    public static void SetWindowBounds(IntPtr hwnd, int left, int top, int width, int height)
        => SetWindowPos(hwnd, IntPtr.Zero, left, top, width, height,
                        SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);

    /// <summary>현재 포그라운드 창 핸들.</summary>
    public static IntPtr CurrentForegroundWindow() => GetForegroundWindow();
}
```

- [ ] **Step 6: 보조 모니터용 차단 창 작성**

`GameTimerPro/Views/BlockerWindow.xaml`

```xml
<Window x:Class="GameTimerPro.Views.BlockerWindow"
        xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="화면 잠금"
        WindowStyle="None"
        ResizeMode="NoResize"
        ShowInTaskbar="False"
        Topmost="True"
        Background="#F2000000">

    <Grid>
        <StackPanel VerticalAlignment="Center" HorizontalAlignment="Center">
            <TextBlock Text="🔒"
                       FontSize="96"
                       HorizontalAlignment="Center"
                       Foreground="White"/>
            <TextBlock Text="사용 시간이 종료되었습니다"
                       FontSize="28"
                       Foreground="White"
                       HorizontalAlignment="Center"
                       Margin="0,20,0,0"/>
            <TextBlock Text="주 모니터에서 비밀번호를 입력하세요"
                       FontSize="16"
                       Foreground="#BDC3C7"
                       HorizontalAlignment="Center"
                       Margin="0,10,0,0"/>
        </StackPanel>
    </Grid>
</Window>
```

`GameTimerPro/Views/BlockerWindow.xaml.cs`

```csharp
using System.Windows;

namespace GameTimerPro.Views;

/// <summary>
/// 보조 모니터를 덮는 차단 창. 비밀번호 입력 UI 는 없다.
/// 비밀번호 없이 닫히지 않도록 <see cref="AllowClose"/>가 true 일 때만 닫힌다.
/// </summary>
public partial class BlockerWindow : Window
{
    /// <summary>LockManager 가 정리 시점에 true 로 바꾼다.</summary>
    public bool AllowClose { get; set; }

    public BlockerWindow()
    {
        InitializeComponent();

        Closing += (_, e) =>
        {
            if (!AllowClose)
                e.Cancel = true;
        };
    }
}
```

- [ ] **Step 7: `LockManager`가 전 모니터에 창을 만들도록 교체**

`GameTimerPro/Services/LockManager.cs`의 `CreateLockWindows`와 `CloseLockWindows`를 아래로 교체한다.

```csharp
    private void CreateLockWindows()
    {
        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            var screens = System.Windows.Forms.Screen.AllScreens
                .Select(s => new ScreenInfo(
                    s.Bounds.Left, s.Bounds.Top, s.Bounds.Width, s.Bounds.Height, s.Primary))
                .ToList();

            var placements = LockWindowLayout.Compute(screens);

            Views.LockScreen? primaryWindow = null;

            foreach (var placement in placements)
            {
                if (placement.ShowsPasswordUi)
                {
                    primaryWindow = new Views.LockScreen(_gate!, _customMessage);
                    primaryWindow.UnlockSuccessful += (_, _) => UnlockScreen();

                    ShowAt(primaryWindow, placement);
                    _lockWindows.Add(primaryWindow);
                }
                else
                {
                    var blocker = new Views.BlockerWindow();

                    ShowAt(blocker, placement);
                    _lockWindows.Add(blocker);
                }
            }

            // 비밀번호 창을 마지막에 활성화해 입력 포커스를 확보한다
            primaryWindow?.Activate();
            primaryWindow?.Focus();
        });
    }

    /// <summary>창을 표시한 뒤 물리 픽셀 좌표로 배치한다.</summary>
    private static void ShowAt(Window window, LockWindowPlacement placement)
    {
        window.WindowStartupLocation = WindowStartupLocation.Manual;
        window.WindowStyle = WindowStyle.None;
        window.ResizeMode = ResizeMode.NoResize;
        window.ShowInTaskbar = false;
        window.Topmost = true;

        window.Show();   // 핸들이 생성되어야 SetWindowPos 를 쓸 수 있다

        var hwnd = new System.Windows.Interop.WindowInteropHelper(window).Handle;

        Helpers.WindowsApiHelper.SetWindowBounds(
            hwnd, placement.Left, placement.Top, placement.Width, placement.Height);
    }

    private void CloseLockWindows()
    {
        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            foreach (var window in _lockWindows)
            {
                try
                {
                    switch (window)
                    {
                        case Views.BlockerWindow blocker:
                            blocker.AllowClose = true;
                            break;

                        case Views.LockScreen lockScreen when lockScreen.DialogResult != true:
                            // 해제 성공 경로가 아니면 강제로 닫을 수 없으므로 표시만 바꾼다
                            lockScreen.DialogResult = true;
                            break;
                    }

                    window.Close();
                }
                catch
                {
                    // 이미 닫힌 창은 무시
                }
            }

            _lockWindows.Clear();
        });
    }
```

파일 상단 `using`에 아래를 추가한다.

```csharp
using System.Linq;
```

> **중요:** 기존 `lockScreen.ShowDialog()` 호출은 제거되었다. `ShowDialog`는 호출 스레드를 블록해 P1-10의 재진입 교착을 유발했다. 이제 모든 창을 `Show()`로 띄우고 `Topmost`로 유지한다.

- [ ] **Step 8: `LockScreen`의 `DialogResult` 의존 제거**

`ShowDialog` 없이 `Show()`로 띄운 창에 `DialogResult`를 설정하면 `InvalidOperationException`이 발생한다. `LockScreen.xaml.cs`에서 `DialogResult` 사용을 내부 플래그로 바꾼다.

- 필드 추가: `private bool _unlocked;`
- `Closing` 핸들러: `if (DialogResult != true)` → `if (!_unlocked)`
- 해제 성공 분기: `DialogResult = true;` → `_unlocked = true;`
- `#if DEBUG` F12 분기: `DialogResult = true;` → `_unlocked = true;`
- 공개 속성 추가: `public bool IsUnlocked => _unlocked;`

그리고 `LockManager.CloseLockWindows`의 `case Views.LockScreen lockScreen when lockScreen.DialogResult != true:` 블록을 아래로 교체한다.

```csharp
                        case Views.LockScreen lockScreen:
                            lockScreen.ForceUnlockForShutdown();
                            break;
```

`LockScreen.xaml.cs`에 메서드를 추가한다.

```csharp
    /// <summary>LockManager 가 정리할 때만 호출한다. 창의 닫기 방지를 해제한다.</summary>
    internal void ForceUnlockForShutdown() => _unlocked = true;
```

- [ ] **Step 9: 빌드 및 전체 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, 전체 테스트 PASS.

- [ ] **Step 10: 수동 검증**

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 단일 모니터에서 1분 타이머 만료 | 화면 전체가 덮이고 비밀번호 입력 가능 |
| 2 | **모니터 2대 연결 후** 만료 | **두 화면 모두 덮임.** 보조 화면에는 "주 모니터에서 비밀번호를 입력하세요" 표시 |
| 3 | 보조 화면 쪽으로 마우스 이동 | 바탕화면/작업표시줄에 접근 불가 |
| 4 | 주 모니터에서 정답 입력 | **두 창 모두** 닫힘 |
| 5 | 모니터 배율을 100%/150%로 다르게 설정 후 반복 | 두 화면 모두 빈틈 없이 덮임 |

- [ ] **Step 11: 커밋**

```powershell
git add GameTimerPro/Services/LockWindowLayout.cs GameTimerPro/Helpers/WindowsApiHelper.cs `
        GameTimerPro/Views/BlockerWindow.xaml GameTimerPro/Views/BlockerWindow.xaml.cs `
        GameTimerPro/Views/LockScreen.xaml.cs GameTimerPro/Services/LockManager.cs Tests/
git commit -m "fix: 모든 모니터를 덮도록 잠금 창 확장 (P0-4)"
```

---

## Task 8: 훅 설치 실패 보고 및 마우스 차단

**Files:**
- Create: `GameTimerPro/Helpers/MouseBlockPolicy.cs`
- Test: `Tests/GameTimerPro.Tests/MouseBlockPolicyTests.cs`
- Modify: `GameTimerPro/Helpers/KeyboardHook.cs:37-52`
- Modify: `GameTimerPro/Helpers/MouseHook.cs`
- Modify: `GameTimerPro/Services/LockManager.cs` (훅 실패 시 경고)

**Interfaces:**
- Consumes: `WindowsApiHelper.CurrentForegroundWindow()` (Task 7)
- Produces:
  - `bool KeyboardHook.Install()` — 성공 여부 반환
  - `bool MouseHook.Install()` — 성공 여부 반환
  - `ISet<IntPtr> MouseHook.AllowedWindows { get; }`
  - `static bool MouseBlockPolicy.ShouldBlock(int message, IntPtr foregroundWindow, IReadOnlyCollection<IntPtr> allowedWindows)`
  - `event EventHandler<string>? LockManager.HookInstallFailed`

**배경:** P1-1(실패 무시)과 마우스 미차단을 함께 해결한다. 잠금 창이 포그라운드가 아닐 때만 마우스 버튼을 차단해, 정상적인 비밀번호 입력은 방해하지 않는다.

- [ ] **Step 1: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/MouseBlockPolicyTests.cs`

```csharp
using System;
using System.Collections.Generic;
using GameTimerPro.Helpers;
using Xunit;

namespace GameTimerPro.Tests;

public class MouseBlockPolicyTests
{
    private const int WM_MOUSEMOVE = 0x0200;
    private const int WM_LBUTTONDOWN = 0x0201;
    private const int WM_RBUTTONDOWN = 0x0204;
    private const int WM_MBUTTONDOWN = 0x0207;

    private static readonly IntPtr LockWindow = new(1000);
    private static readonly IntPtr OtherWindow = new(2000);

    [Fact]
    public void ShouldBlock_MouseMove_IsNeverBlocked()
    {
        // 커서가 얼어붙으면 사용자가 고장으로 오인한다
        var allowed = new List<IntPtr> { LockWindow };

        Assert.False(MouseBlockPolicy.ShouldBlock(WM_MOUSEMOVE, OtherWindow, allowed));
    }

    [Fact]
    public void ShouldBlock_ClickOnNonLockWindow_IsBlocked()
    {
        var allowed = new List<IntPtr> { LockWindow };

        Assert.True(MouseBlockPolicy.ShouldBlock(WM_LBUTTONDOWN, OtherWindow, allowed));
        Assert.True(MouseBlockPolicy.ShouldBlock(WM_RBUTTONDOWN, OtherWindow, allowed));
        Assert.True(MouseBlockPolicy.ShouldBlock(WM_MBUTTONDOWN, OtherWindow, allowed));
    }

    [Fact]
    public void ShouldBlock_ClickOnLockWindow_IsAllowed()
    {
        var allowed = new List<IntPtr> { LockWindow };

        Assert.False(MouseBlockPolicy.ShouldBlock(WM_LBUTTONDOWN, LockWindow, allowed));
    }

    [Fact]
    public void ShouldBlock_WithEmptyAllowList_BlocksAllClicks()
    {
        // fail-closed: 허용 목록이 비어 있으면 전부 차단한다
        var allowed = new List<IntPtr>();

        Assert.True(MouseBlockPolicy.ShouldBlock(WM_LBUTTONDOWN, LockWindow, allowed));
    }

    [Fact]
    public void ShouldBlock_MultipleLockWindows_AllowsEachOfThem()
    {
        var secondLockWindow = new IntPtr(1001);
        var allowed = new List<IntPtr> { LockWindow, secondLockWindow };

        Assert.False(MouseBlockPolicy.ShouldBlock(WM_LBUTTONDOWN, LockWindow, allowed));
        Assert.False(MouseBlockPolicy.ShouldBlock(WM_LBUTTONDOWN, secondLockWindow, allowed));
        Assert.True(MouseBlockPolicy.ShouldBlock(WM_LBUTTONDOWN, OtherWindow, allowed));
    }
}
```

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~MouseBlockPolicyTests"
```

기대 결과: **컴파일 오류** — `MouseBlockPolicy` 없음.

- [ ] **Step 3: 구현 작성**

`GameTimerPro/Helpers/MouseBlockPolicy.cs`

```csharp
using System;
using System.Collections.Generic;
using System.Linq;

namespace GameTimerPro.Helpers;

/// <summary>
/// 잠금 중 마우스 이벤트를 차단할지 판정한다.
/// 이동은 항상 허용하고(커서가 얼면 고장으로 오인된다), 버튼 이벤트는
/// 포그라운드 창이 잠금 창일 때만 허용한다.
/// </summary>
public static class MouseBlockPolicy
{
    private const int WM_LBUTTONDOWN = 0x0201;
    private const int WM_LBUTTONUP = 0x0202;
    private const int WM_RBUTTONDOWN = 0x0204;
    private const int WM_RBUTTONUP = 0x0205;
    private const int WM_MBUTTONDOWN = 0x0207;
    private const int WM_MBUTTONUP = 0x0208;
    private const int WM_XBUTTONDOWN = 0x020B;
    private const int WM_XBUTTONUP = 0x020C;
    private const int WM_LBUTTONDBLCLK = 0x0203;
    private const int WM_RBUTTONDBLCLK = 0x0206;

    private static readonly HashSet<int> ButtonMessages = new()
    {
        WM_LBUTTONDOWN, WM_LBUTTONUP,
        WM_RBUTTONDOWN, WM_RBUTTONUP,
        WM_MBUTTONDOWN, WM_MBUTTONUP,
        WM_XBUTTONDOWN, WM_XBUTTONUP,
        WM_LBUTTONDBLCLK, WM_RBUTTONDBLCLK
    };

    public static bool ShouldBlock(
        int message,
        IntPtr foregroundWindow,
        IReadOnlyCollection<IntPtr> allowedWindows)
    {
        if (!ButtonMessages.Contains(message))
            return false;

        if (allowedWindows.Count == 0)
            return true;      // fail-closed

        return !allowedWindows.Contains(foregroundWindow);
    }
}
```

- [ ] **Step 4: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~MouseBlockPolicyTests"
```

기대 결과: **5개 테스트 모두 PASS.**

- [ ] **Step 5: `KeyboardHook.Install()`이 실패를 보고하도록 수정**

`GameTimerPro/Helpers/KeyboardHook.cs:37-52`를 교체한다.

```csharp
    /// <summary>훅을 설치한다. 성공하면 true.</summary>
    public bool Install()
    {
        if (_isEnabled)
            return true;

        _proc = HookCallback;

        using var curProcess = Process.GetCurrentProcess();
        using var curModule = curProcess.MainModule;

        if (curModule is null)
            return false;

        _hookID = SetWindowsHookEx(WH_KEYBOARD_LL, _proc,
            GetModuleHandle(curModule.ModuleName), 0);

        if (_hookID == IntPtr.Zero)
        {
            // 설치 실패를 성공으로 위장하지 않는다. 호출자가 사용자에게 알려야 한다.
            _proc = null;
            return false;
        }

        _isEnabled = true;
        return true;
    }
```

- [ ] **Step 6: `MouseHook`이 실제로 차단하도록 수정**

`GameTimerPro/Helpers/MouseHook.cs`에서 `Install`과 `HookCallback`을 교체하고 `AllowedWindows`를 추가한다.

먼저 필드 영역에 추가:

```csharp
    /// <summary>클릭을 허용할 창 핸들 목록. 비어 있으면 모든 클릭을 차단한다.</summary>
    public HashSet<IntPtr> AllowedWindows { get; } = new();
```

`Install` 교체:

```csharp
    /// <summary>훅을 설치한다. 성공하면 true.</summary>
    public bool Install()
    {
        if (_isEnabled)
            return true;

        _proc = HookCallback;

        using var curProcess = Process.GetCurrentProcess();
        using var curModule = curProcess.MainModule;

        if (curModule is null)
            return false;

        _hookID = SetWindowsHookEx(WH_MOUSE_LL, _proc,
            GetModuleHandle(curModule.ModuleName), 0);

        if (_hookID == IntPtr.Zero)
        {
            _proc = null;
            return false;
        }

        _isEnabled = true;
        return true;
    }
```

`HookCallback` 교체:

```csharp
    private IntPtr HookCallback(int nCode, IntPtr wParam, IntPtr lParam)
    {
        if (nCode >= 0)
        {
            var message = (int)wParam;

            if (MouseBlockPolicy.ShouldBlock(
                    message,
                    WindowsApiHelper.CurrentForegroundWindow(),
                    AllowedWindows.ToArray()))
            {
                return (IntPtr)1;   // 차단
            }
        }

        return CallNextHookEx(_hookID, nCode, wParam, lParam);
    }
```

파일 상단 `using`에 `using System.Collections.Generic;`과 `using System.Linq;`을 추가하고, 사용하지 않게 된 `MouseMoved` / `MouseClicked` 이벤트와 `MSLLHOOKSTRUCT` / `POINT` 구조체는 삭제한다.

- [ ] **Step 7: `LockManager`가 훅 실패를 알리고 창 핸들을 등록하도록 수정**

`LockManager` 클래스에 이벤트를 추가한다.

```csharp
    /// <summary>훅 설치에 실패했을 때 발생한다. 인자는 사용자에게 보여줄 메시지.</summary>
    public event EventHandler<string>? HookInstallFailed;
```

`LockScreen` 메서드의 `try` 블록 안에서 훅 설치 부분을 교체한다.

```csharp
            _keyboardHook = new KeyboardHook();
            var keyboardOk = _keyboardHook.Install();

            _mouseHook = new MouseHook();
            var mouseOk = _mouseHook.Install();

            CreateLockWindows();

            // 잠금 창 핸들을 마우스 훅 허용 목록에 등록한다
            RegisterLockWindowHandles();

            _isLocked = true;
            Locked?.Invoke(this, EventArgs.Empty);

            if (!keyboardOk || !mouseOk)
            {
                var failed = !keyboardOk && !mouseOk ? "키보드/마우스"
                           : !keyboardOk ? "키보드"
                           : "마우스";

                HookInstallFailed?.Invoke(this,
                    $"{failed} 입력 차단을 설치하지 못했습니다. 잠금 화면은 표시되지만 " +
                    "일부 단축키로 우회될 수 있습니다. 프로그램을 관리자 권한으로 실행해 보세요.");
            }
```

그리고 메서드를 추가한다.

```csharp
    private void RegisterLockWindowHandles()
    {
        if (_mouseHook is null)
            return;

        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            foreach (var window in _lockWindows)
            {
                var hwnd = new System.Windows.Interop.WindowInteropHelper(window).Handle;

                if (hwnd != IntPtr.Zero)
                    _mouseHook.AllowedWindows.Add(hwnd);
            }
        });
    }
```

- [ ] **Step 8: `MainViewModel`이 훅 실패를 사용자에게 알리도록 구독**

생성자의 `_lockManager.Unlocked += OnScreenUnlocked;` 아래에 추가한다.

```csharp
        _lockManager.HookInstallFailed += (_, message) =>
            _uiDispatcher.Invoke(() => System.Windows.MessageBox.Show(
                message, "입력 차단 경고",
                System.Windows.MessageBoxButton.OK,
                System.Windows.MessageBoxImage.Warning));
```

- [ ] **Step 9: 빌드 및 전체 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, 전체 테스트 PASS.

- [ ] **Step 10: 수동 검증**

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 타이머 만료 후 잠금 화면에서 비밀번호 입력창 클릭 | 정상 클릭됨 |
| 2 | 잠금 중 `Win` 키 | 시작 메뉴가 열리지 않음 |
| 3 | 잠금 중 `Alt+Tab` | 창 전환되지 않음 |
| 4 | 잠금 중 작업표시줄 위치에서 우클릭 | 컨텍스트 메뉴가 뜨지 않음 |
| 5 | 잠금 중 마우스 이동 | 커서가 부드럽게 움직임 (얼지 않음) |

- [ ] **Step 11: 커밋**

```powershell
git add GameTimerPro/Helpers/MouseBlockPolicy.cs GameTimerPro/Helpers/KeyboardHook.cs `
        GameTimerPro/Helpers/MouseHook.cs GameTimerPro/Services/LockManager.cs `
        GameTimerPro/ViewModels/MainViewModel.cs Tests/
git commit -m "fix: 훅 설치 실패 보고 및 마우스 클릭 실제 차단 (P1-1)"
```

---

## Task 9: 단조 시계 기반 타이머

**Files:**
- Create: `GameTimerPro/Services/ITimeSource.cs`
- Create: `Tests/GameTimerPro.Tests/Fakes/FakeTimeSource.cs`
- Test: `Tests/GameTimerPro.Tests/TimerManagerTests.cs`
- Modify: `GameTimerPro/Services/TimerManager.cs` (전체 교체)
- Modify: `GameTimerPro/ViewModels/MainViewModel.cs` (시계 조작 이벤트 구독)

**Interfaces:**
- Consumes: `IUiDispatcher` (Task 3)
- Produces:
  - `interface ITimeSource { long MonotonicMilliseconds { get; } DateTime UtcNow { get; } }`
  - `sealed class SystemTimeSource : ITimeSource`
  - `TimerManager(ITimeSource? timeSource = null)`
  - `void TimerManager.Tick()` — 테스트에서 직접 호출 가능한 틱 처리
  - `event EventHandler? TimerManager.ClockTamperDetected`

**배경:** P0-5(시계 조작)와 P1-4(알림 누락)를 함께 해결한다. 남은 시간을 `Environment.TickCount64`(부팅 이후 단조 증가) 기준으로 계산하면 시스템 시간을 바꿔도 영향을 받지 않는다. 벽시계와의 차이가 임계값을 넘으면 조작으로 간주해 이벤트를 발생시킨다.

- [ ] **Step 1: `ITimeSource` 작성**

`GameTimerPro/Services/ITimeSource.cs`

```csharp
using System;

namespace GameTimerPro.Services;

/// <summary>
/// 시간 조회 추상화.
/// <see cref="MonotonicMilliseconds"/>는 시스템 시간 변경의 영향을 받지 않는다.
/// </summary>
public interface ITimeSource
{
    /// <summary>부팅 이후 경과 밀리초. 단조 증가하며 사용자가 조작할 수 없다.</summary>
    long MonotonicMilliseconds { get; }

    /// <summary>벽시계 UTC 시각. 사용자가 변경할 수 있다.</summary>
    DateTime UtcNow { get; }
}

/// <summary>운영체제 시계를 사용하는 기본 구현.</summary>
public sealed class SystemTimeSource : ITimeSource
{
    public long MonotonicMilliseconds => Environment.TickCount64;

    public DateTime UtcNow => DateTime.UtcNow;
}
```

- [ ] **Step 2: `FakeTimeSource` 작성**

`Tests/GameTimerPro.Tests/Fakes/FakeTimeSource.cs`

```csharp
using System;
using GameTimerPro.Services;

namespace GameTimerPro.Tests.Fakes;

/// <summary>단조 시계와 벽시계를 따로 움직일 수 있는 테스트용 시간 소스.</summary>
public sealed class FakeTimeSource : ITimeSource
{
    public long MonotonicMilliseconds { get; private set; } = 1_000_000;

    public DateTime UtcNow { get; private set; } = new(2026, 1, 1, 12, 0, 0, DateTimeKind.Utc);

    /// <summary>정상적인 시간 경과. 두 시계가 함께 움직인다.</summary>
    public void Advance(TimeSpan amount)
    {
        MonotonicMilliseconds += (long)amount.TotalMilliseconds;
        UtcNow += amount;
    }

    /// <summary>사용자가 시스템 시계만 조작한 상황. 단조 시계는 그대로 둔다.</summary>
    public void TamperWallClock(TimeSpan offset) => UtcNow += offset;
}
```

- [ ] **Step 3: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/TimerManagerTests.cs`

```csharp
using System;
using System.Collections.Generic;
using GameTimerPro.Services;
using GameTimerPro.Tests.Fakes;
using Xunit;

namespace GameTimerPro.Tests;

public class TimerManagerTests
{
    /// <summary>지정한 시간만큼 전진시키며 1초 간격으로 Tick 을 호출한다.</summary>
    private static void RunFor(TimerManager timer, FakeTimeSource clock, TimeSpan total)
    {
        var ticks = (int)total.TotalSeconds;

        for (var i = 0; i < ticks; i++)
        {
            clock.Advance(TimeSpan.FromSeconds(1));
            timer.Tick();
        }
    }

    [Fact]
    public void StartTimer_RemainingTimeCountsDown()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(5));

        Assert.Equal(25, Math.Round(timer.RemainingTime.TotalMinutes));
    }

    [Fact]
    public void TimeExpired_FiresWhenDurationElapses()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);
        var expiredCount = 0;

        timer.TimeExpired += (_, _) => expiredCount++;

        timer.StartTimer(TimeSpan.FromMinutes(1));
        RunFor(timer, clock, TimeSpan.FromSeconds(61));

        Assert.Equal(1, expiredCount);
    }

    [Fact]
    public void WallClockRolledBack_DoesNotExtendRemainingTime()
    {
        // P0-5: 시계를 1시간 되돌려도 남은 시간이 늘어나면 안 된다
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(10));

        var beforeTamper = timer.RemainingTime;

        clock.TamperWallClock(TimeSpan.FromHours(-1));
        timer.Tick();

        Assert.True(timer.RemainingTime <= beforeTamper,
            $"시계 조작 후 남은 시간이 늘어났습니다: {beforeTamper} → {timer.RemainingTime}");
        Assert.Equal(20, Math.Round(timer.RemainingTime.TotalMinutes));
    }

    [Fact]
    public void WallClockRolledForward_DoesNotShortenRemainingTime()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(10));

        clock.TamperWallClock(TimeSpan.FromHours(5));
        timer.Tick();

        Assert.Equal(20, Math.Round(timer.RemainingTime.TotalMinutes));
    }

    [Fact]
    public void ClockTamperDetected_FiresWhenWallClockJumps()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);
        var tamperCount = 0;

        timer.ClockTamperDetected += (_, _) => tamperCount++;

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(1));

        Assert.Equal(0, tamperCount);       // 정상 경과에서는 발생하지 않는다

        clock.TamperWallClock(TimeSpan.FromMinutes(-10));
        timer.Tick();

        Assert.Equal(1, tamperCount);
    }

    [Fact]
    public void TenMinuteAlert_FiresExactlyOnce()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);
        var alerts = new List<int>();

        timer.MinutesRemainingAlert += (_, minutes) => alerts.Add(minutes);

        timer.StartTimer(TimeSpan.FromMinutes(15));
        RunFor(timer, clock, TimeSpan.FromMinutes(12));

        Assert.Equal(new[] { 10 }, alerts);
    }

    [Fact]
    public void TenMinuteAlert_FiresEvenWhenTickIsLate()
    {
        // P1-4: 틱이 늦게 들어와 10분 지점을 건너뛰어도 알림은 발생해야 한다
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);
        var alerts = new List<int>();

        timer.MinutesRemainingAlert += (_, minutes) => alerts.Add(minutes);

        timer.StartTimer(TimeSpan.FromMinutes(15));

        clock.Advance(TimeSpan.FromMinutes(7));   // 남은 8분 — 10분 지점을 건너뜀
        timer.Tick();

        Assert.Contains(10, alerts);
    }

    [Fact]
    public void CustomAlert_FiresAtConfiguredMinutes()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);
        var alerts = new List<int>();

        timer.MinutesRemainingAlert += (_, minutes) => alerts.Add(minutes);

        timer.StartTimer(TimeSpan.FromMinutes(15), customAlertMinutes: 3);
        RunFor(timer, clock, TimeSpan.FromMinutes(13));

        Assert.Equal(new[] { 10, 3 }, alerts);
    }

    [Fact]
    public void PauseAndResume_PreservesRemainingTime()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(10));

        timer.PauseTimer();
        clock.Advance(TimeSpan.FromHours(2));      // 일시정지 중 흐른 시간은 무시되어야 한다
        timer.ResumeTimer();
        timer.Tick();

        Assert.Equal(20, Math.Round(timer.RemainingTime.TotalMinutes));
    }

    [Fact]
    public void StopTimer_ResetsRemainingTime()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(5));
        timer.StopTimer();

        Assert.Equal(TimeSpan.Zero, timer.RemainingTime);
        Assert.False(timer.IsRunning);
    }

    [Fact]
    public void AddTime_ExtendsRemainingTime()
    {
        var clock = new FakeTimeSource();
        var timer = new TimerManager(clock);

        timer.StartTimer(TimeSpan.FromMinutes(30));
        RunFor(timer, clock, TimeSpan.FromMinutes(10));
        timer.AddTime(TimeSpan.FromMinutes(15));
        timer.Tick();

        Assert.Equal(35, Math.Round(timer.RemainingTime.TotalMinutes));
    }
}
```

- [ ] **Step 4: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~TimerManagerTests"
```

기대 결과: **컴파일 오류** — `TimerManager(ITimeSource)` 생성자와 `Tick()`, `ClockTamperDetected`가 없음.

- [ ] **Step 5: `TimerManager.cs` 전체 교체**

```csharp
using System;
using System.Timers;

namespace GameTimerPro.Services;

/// <summary>
/// 카운트다운 타이머.
/// 남은 시간은 <see cref="ITimeSource.MonotonicMilliseconds"/> 기준으로 계산하므로
/// 시스템 시간을 조작해도 늘어나거나 줄어들지 않는다.
/// </summary>
public class TimerManager : IDisposable
{
    /// <summary>이 이상 벌어지면 시계 조작으로 간주한다.</summary>
    private static readonly TimeSpan TamperThreshold = TimeSpan.FromSeconds(30);

    private readonly ITimeSource _timeSource;

    private System.Timers.Timer? _mainTimer;

    private long _durationMs;
    private long _elapsedBeforePauseMs;
    private long _segmentStartMono;
    private DateTime _segmentStartUtc;

    private bool _isPaused;
    private bool _isRunning;

    private int _customAlertMinutes;
    private bool _alert10MinShown;
    private bool _alertCustomMinShown;
    private bool _tamperReported;

    public event EventHandler<TimeSpan>? TimeUpdated;
    public event EventHandler<int>? MinutesRemainingAlert;
    public event EventHandler? TimeExpired;

    /// <summary>벽시계가 단조 시계와 크게 어긋났을 때 발생한다.</summary>
    public event EventHandler? ClockTamperDetected;

    public TimerManager(ITimeSource? timeSource = null)
        => _timeSource = timeSource ?? new SystemTimeSource();

    public TimeSpan RemainingTime
    {
        get
        {
            if (!_isRunning)
                return TimeSpan.Zero;

            var remainingMs = _durationMs - ElapsedMs();
            return remainingMs > 0 ? TimeSpan.FromMilliseconds(remainingMs) : TimeSpan.Zero;
        }
    }

    public bool IsRunning => _isRunning;

    public bool IsPaused => _isPaused;

    public void StartTimer(TimeSpan duration, int customAlertMinutes = 0)
    {
        StopInternalTimer();

        _durationMs = (long)duration.TotalMilliseconds;
        _elapsedBeforePauseMs = 0;
        _customAlertMinutes = customAlertMinutes;

        _alert10MinShown = false;
        _alertCustomMinShown = false;
        _tamperReported = false;

        _isPaused = false;
        _isRunning = true;

        BeginSegment();

        _mainTimer = new System.Timers.Timer(1000);
        _mainTimer.Elapsed += OnTimerElapsed;
        _mainTimer.Start();
    }

    public void PauseTimer()
    {
        if (!_isRunning || _isPaused)
            return;

        _elapsedBeforePauseMs = ElapsedMs();
        _isPaused = true;
        _mainTimer?.Stop();
    }

    public void ResumeTimer()
    {
        if (!_isRunning || !_isPaused)
            return;

        _isPaused = false;
        BeginSegment();
        _mainTimer?.Start();
    }

    public void StopTimer()
    {
        StopInternalTimer();

        _isRunning = false;
        _isPaused = false;
        _durationMs = 0;
        _elapsedBeforePauseMs = 0;
    }

    /// <summary>남은 시간을 연장한다. 부모의 "연장 승인"에 사용한다.</summary>
    public void AddTime(TimeSpan additionalTime)
        => _durationMs += (long)additionalTime.TotalMilliseconds;

    /// <summary>
    /// 1초마다 호출되는 틱 처리. 내부 타이머 스레드와 단위 테스트에서 호출한다.
    /// </summary>
    public void Tick()
    {
        if (!_isRunning || _isPaused)
            return;

        DetectClockTamper();

        var remaining = RemainingTime;

        if (remaining <= TimeSpan.Zero)
        {
            StopInternalTimer();
            _isRunning = false;
            TimeExpired?.Invoke(this, EventArgs.Empty);
            return;
        }

        TimeUpdated?.Invoke(this, remaining);

        // 임계값 이하로 내려오면 발생시킨다. 상한 조건을 두지 않으므로
        // 틱이 늦게 들어와 지점을 건너뛰어도 알림이 누락되지 않는다.
        if (!_alert10MinShown && remaining.TotalMinutes <= 10)
        {
            _alert10MinShown = true;
            MinutesRemainingAlert?.Invoke(this, 10);
        }

        if (_customAlertMinutes > 0 &&
            !_alertCustomMinShown &&
            remaining.TotalMinutes <= _customAlertMinutes)
        {
            _alertCustomMinShown = true;
            MinutesRemainingAlert?.Invoke(this, _customAlertMinutes);
        }
    }

    private void OnTimerElapsed(object? sender, ElapsedEventArgs e) => Tick();

    /// <summary>현재 구간의 시작점을 두 시계 모두에 기록한다.</summary>
    private void BeginSegment()
    {
        _segmentStartMono = _timeSource.MonotonicMilliseconds;
        _segmentStartUtc = _timeSource.UtcNow;
    }

    private long ElapsedMs()
    {
        if (_isPaused)
            return _elapsedBeforePauseMs;

        var segmentMs = _timeSource.MonotonicMilliseconds - _segmentStartMono;

        // 단조 시계가 뒤로 갈 수는 없지만 방어적으로 0 으로 절삭한다
        if (segmentMs < 0)
            segmentMs = 0;

        return _elapsedBeforePauseMs + segmentMs;
    }

    /// <summary>
    /// 단조 시계 기준 경과와 벽시계 기준 경과를 비교해 조작을 감지한다.
    /// 감지되어도 남은 시간 계산은 영향을 받지 않는다(이미 단조 시계 기준).
    /// 감지 사실만 알려 로그와 경고에 사용한다.
    /// </summary>
    private void DetectClockTamper()
    {
        var monoDeltaMs = _timeSource.MonotonicMilliseconds - _segmentStartMono;
        var expectedUtc = _segmentStartUtc.AddMilliseconds(monoDeltaMs);
        var drift = _timeSource.UtcNow - expectedUtc;

        if (drift.Duration() <= TamperThreshold)
            return;

        if (_tamperReported)
            return;

        _tamperReported = true;
        ClockTamperDetected?.Invoke(this, EventArgs.Empty);
    }

    private void StopInternalTimer()
    {
        if (_mainTimer is null)
            return;

        _mainTimer.Elapsed -= OnTimerElapsed;
        _mainTimer.Stop();
        _mainTimer.Dispose();
        _mainTimer = null;
    }

    public void Dispose() => StopInternalTimer();
}
```

- [ ] **Step 6: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~TimerManagerTests"
```

기대 결과: **11개 테스트 모두 PASS.**

- [ ] **Step 7: `MainViewModel`이 시계 조작을 사용자에게 알리도록 구독**

생성자의 `_timerManager.TimeExpired += OnTimeExpired;` 아래에 추가한다.

```csharp
        _timerManager.ClockTamperDetected += (_, _) =>
            _uiDispatcher.Invoke(() => System.Windows.MessageBox.Show(
                "시스템 시간이 변경된 것으로 감지되었습니다.\n" +
                "남은 시간은 시간 변경의 영향을 받지 않습니다.",
                "시간 변경 감지",
                System.Windows.MessageBoxButton.OK,
                System.Windows.MessageBoxImage.Warning));
```

- [ ] **Step 8: 빌드 및 전체 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, 전체 테스트 PASS.

- [ ] **Step 9: 수동 검증**

> 시스템 시간을 바꾸므로 관리자 권한 PowerShell이 필요하다. 검증 후 시간을 반드시 되돌릴 것.

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 30분 타이머 시작, 1분 대기 | 남은 시간 29분대 |
| 2 | 설정 → 시간 → 시스템 시간을 **1시간 뒤로** 변경 | "시간 변경 감지" 경고 표시 |
| 3 | 남은 시간 확인 | **여전히 29분대** (늘어나지 않음) |
| 4 | 시스템 시간을 원래대로 복구 | 남은 시간 정상 |
| 5 | 15분 타이머로 10분 알림 확인 | 5분 경과 시점에 알림 1회 |

- [ ] **Step 10: 커밋**

```powershell
git add GameTimerPro/Services/ITimeSource.cs GameTimerPro/Services/TimerManager.cs `
        GameTimerPro/ViewModels/MainViewModel.cs Tests/
git commit -m "fix: 단조 시계 기반 타이머로 시계 조작 우회 차단 (P0-5, P1-4)"
```

---

## Task 10: 마무리 정리

**Files:**
- Modify: `GameTimerPro/App.xaml.cs` (전체 교체)
- Modify: `GameTimerPro/Views/SettingsWindow.xaml.cs:22-57, 152-177`
- Modify: `CLAUDE.md`

**Interfaces:**
- Consumes: 전체 태스크의 산출물
- Produces: Sprint 0 완료 상태의 실행 가능한 애플리케이션

**배경:** P1-5(AutoStart 이벤트 오동작), P1-6(아이콘 로드 실패), P1-7(테스트 알림 잔존)과 단일 인스턴스 보장을 처리한다.

- [ ] **Step 1: `App.xaml.cs` 전체 교체**

```csharp
using System;
using System.Threading;
using System.Windows;
using System.Windows.Forms;
using GameTimerPro.Data;
using GameTimerPro.Services;
using GameTimerPro.ViewModels;

namespace GameTimerPro;

public partial class App : System.Windows.Application
{
    private const string SingleInstanceMutexName = @"Global\GameTimerPro.SingleInstance";

    private Mutex? _singleInstanceMutex;
    private NotifyIcon? _notifyIcon;

    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        if (!TryAcquireSingleInstance())
        {
            System.Windows.MessageBox.Show(
                "PC Timer 가 이미 실행 중입니다.",
                "중복 실행",
                MessageBoxButton.OK,
                MessageBoxImage.Information);

            Shutdown();
            return;
        }

        var settingsRepository = new SettingsRepository();
        var settings = settingsRepository.LoadSettings();

        _notifyIcon = new NotifyIcon
        {
            Visible = true,
            Text = "PC Timer",
            Icon = LoadTrayIcon()
        };

        var notificationManager = new NotificationManager(
            _notifyIcon,
            settings.SoundEnabled,
            settings.NotificationSound);

        var viewModel = new MainViewModel(notificationManager);
        var mainWindow = new MainWindow { DataContext = viewModel };

        MainWindow = mainWindow;
        mainWindow.Show();

        if (settings.AutoStartTimer && !string.IsNullOrWhiteSpace(settings.PasswordHash))
        {
            mainWindow.Loaded += (_, _) =>
            {
                viewModel.SetTimerMinutes(settings.DefaultTimerMinutes);
                viewModel.StartTimerCommand.Execute(null);
            };
        }
    }

    /// <summary>
    /// 중복 실행을 막는다. 두 인스턴스가 동시에 훅을 설치하면
    /// 잠금 해제 후 훅이 남는 문제가 생긴다.
    /// </summary>
    private bool TryAcquireSingleInstance()
    {
        _singleInstanceMutex = new Mutex(initiallyOwned: true, SingleInstanceMutexName, out var createdNew);
        return createdNew;
    }

    /// <summary>
    /// 트레이 아이콘을 로드한다.
    /// 단일 파일 배포에서는 실행 파일 옆에 icon.ico 가 없으므로
    /// 실행 파일에 포함된 아이콘을 우선 사용한다.
    /// </summary>
    private static System.Drawing.Icon LoadTrayIcon()
    {
        try
        {
            var exePath = Environment.ProcessPath;

            if (!string.IsNullOrEmpty(exePath))
            {
                var extracted = System.Drawing.Icon.ExtractAssociatedIcon(exePath);

                if (extracted is not null)
                    return extracted;
            }
        }
        catch
        {
            // 아래 기본 아이콘으로 폴백
        }

        return System.Drawing.SystemIcons.Application;
    }

    protected override void OnExit(ExitEventArgs e)
    {
        _notifyIcon?.Dispose();

        if (_singleInstanceMutex is not null)
        {
            try
            {
                _singleInstanceMutex.ReleaseMutex();
            }
            catch (ApplicationException)
            {
                // 소유하지 않은 경우 무시
            }

            _singleInstanceMutex.Dispose();
        }

        base.OnExit(e);
    }
}
```

- [ ] **Step 2: `SettingsWindow`의 AutoStart 이벤트 오동작 수정**

`GameTimerPro/Views/SettingsWindow.xaml.cs`에 필드를 추가한다.

```csharp
    private bool _isLoading;
```

`LoadSettings()` 본문을 `_isLoading` 가드로 감싼다.

```csharp
    private void LoadSettings()
    {
        _isLoading = true;

        try
        {
            // ... 기존 본문 전체 그대로 ...
        }
        finally
        {
            _isLoading = false;
        }
    }
```

`AutoStartCheckBox_Changed` 맨 앞에 가드를 추가한다.

```csharp
    private void AutoStartCheckBox_Changed(object sender, RoutedEventArgs e)
    {
        // 설정을 불러오는 중의 IsChecked 대입은 사용자의 조작이 아니다
        if (_isLoading)
            return;

        // ... 기존 본문 ...
    }
```

- [ ] **Step 3: 빌드 및 전체 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, **전체 테스트 PASS (총 48개).**

내역: `PasswordManagerTests` 4 + `PasswordGateTests` 11 + `MainViewModelTests` 11 + `LockWindowLayoutTests` 6 + `MouseBlockPolicyTests` 5 + `TimerManagerTests` 11

- [ ] **Step 4: 릴리스 빌드 및 크기 확인**

```powershell
.\publish.ps1
```

기대 결과: 빌드 성공. exe 크기가 **179MB에서 60MB대로 감소**(`EnableCompressionInSingleFile` 효과).

- [ ] **Step 5: 전체 회귀 수동 검증**

```powershell
.\publish\win-x64\GameTimerPro.exe
```

| # | 항목 | 기대 결과 |
|---|---|---|
| 1 | 두 번 실행 | "PC Timer 가 이미 실행 중입니다." 후 두 번째 인스턴스 종료 |
| 2 | 트레이 아이콘 | 기본 물음표 아이콘이 아니라 프로그램 아이콘 표시 |
| 3 | 시작 직후 | "알림 기능이 정상 작동 중입니다" 테스트 알림이 **뜨지 않음** |
| 4 | 설정 창 열기 → 취소 | `HKCU\...\Run` 레지스트리에 `GameTimerPro` 값이 생기지 않음 (`regedit`로 확인) |
| 5 | 자동 시작 체크 → 저장 | 레지스트리 값 생성됨 |
| 6 | 자동 시작 해제 → 저장 | 레지스트리 값 삭제됨 |
| 7 | Task 5·6·7·8·9의 수동 검증 항목 전체 재확인 | 모두 통과 |

- [ ] **Step 6: `CLAUDE.md`의 사실과 다른 서술 수정**

`CLAUDE.md`에서 아래 두 곳을 바로잡는다.

1. 비밀번호 암호화 설명의 `AES-256` → `PBKDF2-SHA256 (100,000 iterations)`
2. "다중 모니터에서 잠금 화면 누락" 문제 해결 섹션에 아래 문장을 추가한다.

```markdown
> **구현 완료 (Sprint 0):** `Services/LockWindowLayout.cs`가 배치를 계산하고
> `Services/LockManager.cs`가 모든 모니터에 창을 생성한다. 주 모니터에만
> 비밀번호 입력 UI 를 표시하고 나머지는 `Views/BlockerWindow`로 덮는다.
> 다중 DPI 환경 때문에 WPF 의 Left/Top 대신 `WindowsApiHelper.SetWindowBounds`
> (Win32 `SetWindowPos`)로 물리 픽셀 좌표에 배치한다.
```

- [ ] **Step 7: 커밋 및 브랜치 병합 준비**

```powershell
git add GameTimerPro/App.xaml.cs GameTimerPro/Views/SettingsWindow.xaml.cs CLAUDE.md
git commit -m "fix: 단일 인스턴스, 아이콘 로드, 자동시작 이벤트 오동작 수정 (P1-5,6,7)"

git log --oneline master..HEAD
```

기대 결과: Sprint 0의 커밋 10개가 순서대로 표시된다.

---

## Sprint 0 완료 기준 (Definition of Done)

아래가 모두 참이어야 Sprint 0이 끝난 것이다.

- [ ] `dotnet test` 전체 통과 (48개 테스트)
- [ ] `dotnet build` 경고 없이 성공
- [ ] `.\publish.ps1` 성공, 배포본 크기 100MB 미만
- [ ] **틀린 비밀번호로 일시정지/중지/초기화/종료가 불가능하다** (Task 5 수동검증 2번)
- [ ] **연속 6회 실패 시 30초 대기가 걸리고, 대기 중에는 정답도 거부된다**
- [ ] **모니터 2대 환경에서 두 화면이 모두 덮인다**
- [ ] **시스템 시간을 1시간 되돌려도 남은 시간이 늘어나지 않는다**
- [ ] 훅 설치 실패 시 사용자에게 경고가 표시된다
- [ ] 프로그램이 두 번 실행되지 않는다

## Sprint 0에서 의도적으로 다루지 않는 것

아래는 **여전히 우회 가능**하며 Sprint 1의 범위다. Sprint 0 완료 후에도 이 제품을 "뚫을 수 없다"고 광고해서는 안 된다.

| 남은 우회 경로 | 해결 시점 |
|---|---|
| `%AppData%\GameTimerPro\settings.json` 삭제 (P0-2) | Sprint 1 — ProgramData + ACL + HMAC 무결성 |
| 작업 관리자로 프로세스 종료 (P0-3) | Sprint 1(계정 분리) / Sprint 2(Windows 서비스) |
| 부모가 비밀번호를 잊었을 때 복구 불가 | Sprint 1 — 복구 코드 |
| 안전 모드 부팅 | Sprint 1 — 정책 명시 및 문서화 |
| 긴급 비밀번호 설정 UI 부재 | Sprint 1 (`PasswordGate`는 이미 지원) |
