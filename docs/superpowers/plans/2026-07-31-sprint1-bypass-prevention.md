# Sprint 1 — 우회 방지 기반 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> **선행 조건:** Sprint 0(`2026-07-31-sprint0-critical-security-fixes.md`)이 완료되어 master에 병합되어 있어야 한다. 이 계획은 Sprint 0이 만든 `PasswordGate`, `ISettingsRepository`, `ITimeSource`, `LockManager`를 전제로 한다.

**Goal:** 설정 파일을 지우거나 고쳐도 잠금이 풀리지 않고, 부모가 비밀번호를 잊어도 복구할 수 있으며, 모든 우회 시도가 기록에 남는 상태를 만든다.

**Architecture:** 설정을 `%ProgramData%`의 DPAPI 암호화 파일로 옮기고, `HKLM` 레지스트리의 프로비저닝 플래그와 대조해 **파일이 사라진 것을 "첫 실행"이 아니라 "변조"로 판정**한다(fail-closed). 변조가 감지되면 앱은 즉시 복구 모드 잠금 화면을 띄운다. 복구는 설치 시 발급한 1회용 오프라인 복구 코드로만 가능하다. 모든 보안 이벤트는 append-only JSONL 로그에 남는다.

**Tech Stack:** .NET 8 (net8.0-windows), WPF, `System.Security.Cryptography.ProtectedData`, Windows 레지스트리(HKLM), Inno Setup 6, xunit 2.9.2

## Global Constraints

- Sprint 0의 Global Constraints를 모두 승계한다 (SDK 8.0.411, xunit 2.9.2, `PasswordManager.cs` 수정 금지, 한국어 UI, 보안 로직 View 금지, fail-closed, Conventional Commits).
- 추가 NuGet 패키지: `System.Security.Cryptography.ProtectedData` **8.0.0**.
- **DPAPI 스코프는 `DataProtectionScope.LocalMachine`을 사용한다.** `CurrentUser`를 쓰면 관리자(부모) 계정으로 저장한 설정을 표준 계정(자녀)에서 읽지 못한다.
- **레지스트리 쓰기 경로는 `HKLM\SOFTWARE\GameTimerPro`이며 관리자 권한이 필요하다.** 이 쓰기는 인스톨러와 최초 설정 시에만 발생하고, 평시 실행에는 읽기만 한다.
- 작업 브랜치: `sprint1/bypass-prevention`.
- 이 스프린트가 끝나도 **작업 관리자로 프로세스를 종료하면 잠금은 풀린다.** 그 방어는 Sprint 2(Windows 서비스)의 몫이다. 이 사실을 문서와 홍보 문구에서 숨기지 않는다.

---

## File Structure

### 새로 만드는 파일

| 파일 | 책임 |
|---|---|
| `GameTimerPro/Data/ISettingsProtector.cs` | 바이트 배열 암·복호화 추상화 (`DpapiSettingsProtector`, 테스트용 통과 구현) |
| `GameTimerPro/Data/ISettingsFile.cs` | 설정 파일 I/O 추상화 (`FileSystemSettingsFile`) |
| `GameTimerPro/Data/IProvisioningFlag.cs` | "이 PC에 한 번이라도 설정된 적 있음" 플래그 (`RegistryProvisioningFlag`) |
| `GameTimerPro/Data/ProtectedSettingsStore.cs` | 위 셋을 조합한 `ISettingsRepository` 구현. 무결성 판정 포함 |
| `GameTimerPro/Data/SettingsIntegrity.cs` | `enum SettingsIntegrity`, `record SettingsLoadResult` |
| `GameTimerPro/Services/RecoveryCode.cs` | 복구 코드 생성·정규화 (순수 함수) |
| `GameTimerPro/Services/RecoveryGate.cs` | 복구 코드 검증 + 백오프 |
| `GameTimerPro/Views/RecoveryDialog.xaml(.cs)` | 복구 코드 입력 및 비밀번호 재설정 |
| `GameTimerPro/Views/RecoveryCodeDisplayDialog.xaml(.cs)` | 발급된 복구 코드를 보여주고 인쇄/저장 유도 |
| `GameTimerPro/Models/SecurityEvent.cs` | 보안 이벤트 레코드 |
| `GameTimerPro/Data/ILogRepository.cs` + `JsonlLogRepository.cs` | append-only 이벤트 로그 |
| `installer/GameTimerPro.iss` | Inno Setup 스크립트 |
| `installer/README.md` | 인스톨러 빌드 방법 |
| 테스트 6종 | 아래 각 태스크 참조 |

### 수정하는 파일

| 파일 | 변경 내용 |
|---|---|
| `GameTimerPro/GameTimerPro.csproj` | `ProtectedData` 패키지 참조 |
| `GameTimerPro/Models/UserSettings.cs` | `RecoveryCodeHash` 추가 |
| `GameTimerPro/App.xaml.cs` | 무결성 판정 → 변조 시 복구 모드 진입 |
| `GameTimerPro/Views/SettingsWindow.xaml(.cs)` | 긴급 비밀번호 설정, 복구 코드 재발급 |
| `GameTimerPro/Views/LockScreen.xaml(.cs)` | "복구 코드로 해제" 진입점 |
| `GameTimerPro/ViewModels/MainViewModel.cs` | 보안 이벤트 로깅 연결 |
| `GameTimerPro/Services/LockManager.cs` | 잠금/해제 이벤트 로깅 |

---

## Task 1: 보호된 설정 저장소

**Files:**
- Create: `GameTimerPro/Data/ISettingsProtector.cs`
- Create: `GameTimerPro/Data/ISettingsFile.cs`
- Create: `GameTimerPro/Data/IProvisioningFlag.cs`
- Create: `GameTimerPro/Data/SettingsIntegrity.cs`
- Create: `GameTimerPro/Data/ProtectedSettingsStore.cs`
- Test: `Tests/GameTimerPro.Tests/ProtectedSettingsStoreTests.cs`
- Modify: `GameTimerPro/GameTimerPro.csproj`

**Interfaces:**
- Consumes: `ISettingsRepository`, `UserSettings` (Sprint 0)
- Produces:
  - `enum SettingsIntegrity { FirstRun, Ok, Missing, Corrupt }`
  - `sealed record SettingsLoadResult(UserSettings Settings, SettingsIntegrity Integrity)`
  - `interface ISettingsProtector { byte[] Protect(byte[] plaintext); byte[]? Unprotect(byte[] ciphertext); }`
  - `interface ISettingsFile { bool Exists { get; } byte[]? Read(); void Write(byte[] data); }`
  - `interface IProvisioningFlag { bool IsProvisioned { get; } void MarkProvisioned(); }`
  - `sealed class ProtectedSettingsStore : ISettingsRepository` with `SettingsLoadResult LoadWithIntegrity()`

**핵심 판정 규칙:**

| 프로비저닝 플래그 | 설정 파일 | 판정 | 앱 동작 |
|---|---|---|---|
| 없음 | 없음 | `FirstRun` | 기본 설정으로 정상 시작 |
| 없음 | 있음 | `Ok` | 정상 (플래그 기록 후 진행) |
| 있음 | 있음·복호화 성공 | `Ok` | 정상 |
| **있음** | **없음** | **`Missing`** | **변조 — 복구 모드** |
| **있음** | **있음·복호화 실패** | **`Corrupt`** | **변조 — 복구 모드** |

- [ ] **Step 1: 브랜치 생성 및 패키지 추가**

```powershell
git checkout -b sprint1/bypass-prevention
dotnet add GameTimerPro/GameTimerPro.csproj package System.Security.Cryptography.ProtectedData --version 8.0.0
```

- [ ] **Step 2: 추상화 인터페이스 작성**

`GameTimerPro/Data/SettingsIntegrity.cs`

```csharp
using GameTimerPro.Models;

namespace GameTimerPro.Data;

/// <summary>설정을 읽었을 때의 무결성 판정.</summary>
public enum SettingsIntegrity
{
    /// <summary>이 PC 에서 처음 실행. 기본 설정으로 시작해도 안전하다.</summary>
    FirstRun,

    /// <summary>정상적으로 읽혔다.</summary>
    Ok,

    /// <summary>설정된 적이 있는데 파일이 사라졌다. 삭제 시도로 간주한다.</summary>
    Missing,

    /// <summary>파일은 있으나 복호화·역직렬화에 실패했다. 변조로 간주한다.</summary>
    Corrupt
}

/// <summary>설정 로드 결과.</summary>
public sealed record SettingsLoadResult(UserSettings Settings, SettingsIntegrity Integrity)
{
    /// <summary>복구 모드로 진입해야 하는 상태인지.</summary>
    public bool RequiresRecovery => Integrity is SettingsIntegrity.Missing or SettingsIntegrity.Corrupt;
}
```

`GameTimerPro/Data/ISettingsProtector.cs`

```csharp
using System;
using System.Security.Cryptography;

namespace GameTimerPro.Data;

/// <summary>설정 바이트의 암·복호화.</summary>
public interface ISettingsProtector
{
    byte[] Protect(byte[] plaintext);

    /// <summary>복호화에 실패하면 null 을 반환한다(예외를 던지지 않는다).</summary>
    byte[]? Unprotect(byte[] ciphertext);
}

/// <summary>
/// Windows DPAPI 기반 구현.
/// <see cref="DataProtectionScope.LocalMachine"/>을 사용해야
/// 관리자(부모) 계정이 저장한 설정을 표준 계정(자녀)에서도 읽을 수 있다.
/// 목적은 기밀 유지가 아니라 <b>메모장으로 손대는 것을 막는 것</b>이다.
/// </summary>
public sealed class DpapiSettingsProtector : ISettingsProtector
{
    private static readonly byte[] Entropy = "GameTimerPro.Settings.v1"u8.ToArray();

    public byte[] Protect(byte[] plaintext)
        => ProtectedData.Protect(plaintext, Entropy, DataProtectionScope.LocalMachine);

    public byte[]? Unprotect(byte[] ciphertext)
    {
        try
        {
            return ProtectedData.Unprotect(ciphertext, Entropy, DataProtectionScope.LocalMachine);
        }
        catch (CryptographicException)
        {
            return null;
        }
    }
}
```

`GameTimerPro/Data/ISettingsFile.cs`

```csharp
using System;
using System.IO;

namespace GameTimerPro.Data;

/// <summary>설정 파일 I/O 추상화.</summary>
public interface ISettingsFile
{
    bool Exists { get; }

    /// <summary>읽기에 실패하면 null.</summary>
    byte[]? Read();

    void Write(byte[] data);
}

/// <summary>
/// <c>%ProgramData%\GameTimerPro\settings.dat</c> 에 저장하는 구현.
/// ProgramData 를 쓰는 이유는 표준 계정(자녀)에서 쓰기 권한을 제거하기 위해서다.
/// ACL 설정은 인스톨러가 담당한다.
/// </summary>
public sealed class FileSystemSettingsFile : ISettingsFile
{
    private static readonly string DirectoryPath = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
        "GameTimerPro");

    private static readonly string FilePath = Path.Combine(DirectoryPath, "settings.dat");

    public bool Exists => File.Exists(FilePath);

    public byte[]? Read()
    {
        try
        {
            return File.ReadAllBytes(FilePath);
        }
        catch (IOException)
        {
            return null;
        }
        catch (UnauthorizedAccessException)
        {
            return null;
        }
    }

    public void Write(byte[] data)
    {
        Directory.CreateDirectory(DirectoryPath);

        // 원자적 교체: 임시 파일에 쓴 뒤 이동해 중간에 잘린 파일이 남지 않게 한다
        var tempPath = FilePath + ".tmp";

        File.WriteAllBytes(tempPath, data);
        File.Move(tempPath, FilePath, overwrite: true);
    }
}
```

`GameTimerPro/Data/IProvisioningFlag.cs`

```csharp
using Microsoft.Win32;

namespace GameTimerPro.Data;

/// <summary>"이 PC 에서 한 번이라도 설정을 저장한 적이 있는가"를 기록하는 플래그.</summary>
public interface IProvisioningFlag
{
    bool IsProvisioned { get; }

    void MarkProvisioned();
}

/// <summary>
/// <c>HKLM\SOFTWARE\GameTimerPro</c> 에 기록하는 구현.
/// HKLM 은 표준 계정에서 삭제할 수 없으므로, 설정 파일만 지운 뒤
/// "처음 실행인 척" 하는 우회를 막는다.
/// 쓰기에는 관리자 권한이 필요하며 실패해도 예외를 던지지 않는다.
/// </summary>
public sealed class RegistryProvisioningFlag : IProvisioningFlag
{
    private const string KeyPath = @"SOFTWARE\GameTimerPro";
    private const string ValueName = "Provisioned";

    public bool IsProvisioned
    {
        get
        {
            using var key = Registry.LocalMachine.OpenSubKey(KeyPath, writable: false);
            return key?.GetValue(ValueName) is int value && value == 1;
        }
    }

    public void MarkProvisioned()
    {
        try
        {
            using var key = Registry.LocalMachine.CreateSubKey(KeyPath, writable: true);
            key?.SetValue(ValueName, 1, RegistryValueKind.DWord);
        }
        catch (System.UnauthorizedAccessException)
        {
            // 관리자 권한이 없으면 기록하지 못한다.
            // 인스톨러가 이미 기록했다면 문제없고, 아니면 다음 관리자 실행 때 기록된다.
        }
        catch (System.Security.SecurityException)
        {
            // 위와 동일
        }
    }
}
```

- [ ] **Step 3: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/ProtectedSettingsStoreTests.cs`

```csharp
using System;
using System.Text;
using GameTimerPro.Data;
using GameTimerPro.Models;
using Xunit;

namespace GameTimerPro.Tests;

public class ProtectedSettingsStoreTests
{
    /// <summary>암호화 없이 그대로 통과시키는 테스트용 보호기.</summary>
    private sealed class PassthroughProtector : ISettingsProtector
    {
        public bool FailNextUnprotect { get; set; }

        public byte[] Protect(byte[] plaintext) => plaintext;

        public byte[]? Unprotect(byte[] ciphertext) => FailNextUnprotect ? null : ciphertext;
    }

    private sealed class InMemorySettingsFile : ISettingsFile
    {
        private byte[]? _data;

        public bool Exists => _data is not null;

        public byte[]? Read() => _data;

        public void Write(byte[] data) => _data = data;

        public void Delete() => _data = null;

        public void Corrupt() => _data = Encoding.UTF8.GetBytes("이건 JSON 이 아니다");
    }

    private sealed class InMemoryProvisioningFlag : IProvisioningFlag
    {
        public bool IsProvisioned { get; private set; }

        public void MarkProvisioned() => IsProvisioned = true;
    }

    private static (ProtectedSettingsStore store,
                    InMemorySettingsFile file,
                    InMemoryProvisioningFlag flag,
                    PassthroughProtector protector) Create()
    {
        var file = new InMemorySettingsFile();
        var flag = new InMemoryProvisioningFlag();
        var protector = new PassthroughProtector();

        return (new ProtectedSettingsStore(file, protector, flag), file, flag, protector);
    }

    [Fact]
    public void LoadWithIntegrity_OnCleanMachine_ReturnsFirstRun()
    {
        var (store, _, _, _) = Create();

        var result = store.LoadWithIntegrity();

        Assert.Equal(SettingsIntegrity.FirstRun, result.Integrity);
        Assert.False(result.RequiresRecovery);
    }

    [Fact]
    public void SaveThenLoad_RoundTripsSettings()
    {
        var (store, _, _, _) = Create();

        store.SaveSettings(new UserSettings
        {
            PasswordHash = "해시값",
            DefaultTimerMinutes = 90,
            LockScreenMessage = "그만할 시간이야"
        });

        var result = store.LoadWithIntegrity();

        Assert.Equal(SettingsIntegrity.Ok, result.Integrity);
        Assert.Equal("해시값", result.Settings.PasswordHash);
        Assert.Equal(90, result.Settings.DefaultTimerMinutes);
        Assert.Equal("그만할 시간이야", result.Settings.LockScreenMessage);
    }

    [Fact]
    public void SaveSettings_MarksMachineAsProvisioned()
    {
        var (store, _, flag, _) = Create();

        Assert.False(flag.IsProvisioned);

        store.SaveSettings(new UserSettings());

        Assert.True(flag.IsProvisioned);
    }

    [Fact]
    public void LoadWithIntegrity_WhenFileDeletedAfterProvisioning_ReturnsMissing()
    {
        // 이것이 P0-2 의 핵심 시나리오다
        var (store, file, _, _) = Create();

        store.SaveSettings(new UserSettings { PasswordHash = "해시값" });
        file.Delete();

        var result = store.LoadWithIntegrity();

        Assert.Equal(SettingsIntegrity.Missing, result.Integrity);
        Assert.True(result.RequiresRecovery);
    }

    [Fact]
    public void LoadWithIntegrity_WhenFileCorrupted_ReturnsCorrupt()
    {
        var (store, file, _, _) = Create();

        store.SaveSettings(new UserSettings { PasswordHash = "해시값" });
        file.Corrupt();

        var result = store.LoadWithIntegrity();

        Assert.Equal(SettingsIntegrity.Corrupt, result.Integrity);
        Assert.True(result.RequiresRecovery);
    }

    [Fact]
    public void LoadWithIntegrity_WhenDecryptionFails_ReturnsCorrupt()
    {
        var (store, _, _, protector) = Create();

        store.SaveSettings(new UserSettings { PasswordHash = "해시값" });
        protector.FailNextUnprotect = true;

        var result = store.LoadWithIntegrity();

        Assert.Equal(SettingsIntegrity.Corrupt, result.Integrity);
    }

    [Fact]
    public void LoadWithIntegrity_WhenTampered_ReturnsEmptySettingsNotStaleOnes()
    {
        // 변조 시 이전 설정을 그대로 돌려주면 호출자가 정상으로 착각할 수 있다
        var (store, file, _, _) = Create();

        store.SaveSettings(new UserSettings { PasswordHash = "해시값" });
        file.Delete();

        var result = store.LoadWithIntegrity();

        Assert.Null(result.Settings.PasswordHash);
    }

    [Fact]
    public void LoadSettings_OnTamperedState_ThrowsToPreventSilentFailOpen()
    {
        // ISettingsRepository.LoadSettings 는 무결성을 표현할 수 없으므로,
        // 변조 상태에서 조용히 기본 설정을 돌려주는 대신 예외를 던진다.
        var (store, file, _, _) = Create();

        store.SaveSettings(new UserSettings { PasswordHash = "해시값" });
        file.Delete();

        Assert.Throws<SettingsTamperedException>(() => store.LoadSettings());
    }

    [Fact]
    public void LoadWithIntegrity_FileExistsWithoutFlag_TreatedAsOkAndFlagged()
    {
        // 이전 버전에서 업그레이드한 경우: 파일은 있는데 플래그가 없다
        var (store, file, flag, protector) = Create();

        var seed = new ProtectedSettingsStore(file, protector, new InMemoryProvisioningFlag());
        seed.SaveSettings(new UserSettings { PasswordHash = "기존해시" });

        var result = store.LoadWithIntegrity();

        Assert.Equal(SettingsIntegrity.Ok, result.Integrity);
        Assert.Equal("기존해시", result.Settings.PasswordHash);
        Assert.True(flag.IsProvisioned);
    }
}
```

- [ ] **Step 4: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~ProtectedSettingsStoreTests"
```

기대 결과: **컴파일 오류** — `ProtectedSettingsStore`, `SettingsTamperedException` 없음.

- [ ] **Step 5: 구현 작성**

`GameTimerPro/Data/ProtectedSettingsStore.cs`

```csharp
using System;
using System.Text;
using System.Text.Json;
using GameTimerPro.Models;

namespace GameTimerPro.Data;

/// <summary>설정이 삭제·변조된 상태에서 읽기를 시도했을 때 발생한다.</summary>
public sealed class SettingsTamperedException : Exception
{
    public SettingsTamperedException(SettingsIntegrity integrity)
        : base($"설정 무결성 검사에 실패했습니다: {integrity}")
        => Integrity = integrity;

    public SettingsIntegrity Integrity { get; }
}

/// <summary>
/// 암호화된 설정 저장소.
/// 설정 파일의 존재 여부만으로 "첫 실행"을 판단하지 않고,
/// <see cref="IProvisioningFlag"/>와 대조해 삭제 시도를 구분한다(fail-closed).
/// </summary>
public sealed class ProtectedSettingsStore : ISettingsRepository
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = false,
        PropertyNameCaseInsensitive = true
    };

    private readonly ISettingsFile _file;
    private readonly ISettingsProtector _protector;
    private readonly IProvisioningFlag _provisioningFlag;

    public ProtectedSettingsStore(
        ISettingsFile? file = null,
        ISettingsProtector? protector = null,
        IProvisioningFlag? provisioningFlag = null)
    {
        _file = file ?? new FileSystemSettingsFile();
        _protector = protector ?? new DpapiSettingsProtector();
        _provisioningFlag = provisioningFlag ?? new RegistryProvisioningFlag();
    }

    /// <summary>무결성 판정과 함께 설정을 읽는다. 앱 시작 시에는 이 메서드를 사용한다.</summary>
    public SettingsLoadResult LoadWithIntegrity()
    {
        var provisioned = _provisioningFlag.IsProvisioned;

        if (!_file.Exists)
        {
            // 설정된 적 없고 파일도 없다 → 정상적인 첫 실행
            if (!provisioned)
                return new SettingsLoadResult(new UserSettings(), SettingsIntegrity.FirstRun);

            // 설정된 적 있는데 파일이 없다 → 삭제 시도
            return new SettingsLoadResult(new UserSettings(), SettingsIntegrity.Missing);
        }

        var raw = _file.Read();

        if (raw is null || raw.Length == 0)
            return new SettingsLoadResult(new UserSettings(), SettingsIntegrity.Corrupt);

        var plaintext = _protector.Unprotect(raw);

        if (plaintext is null)
            return new SettingsLoadResult(new UserSettings(), SettingsIntegrity.Corrupt);

        UserSettings? settings;

        try
        {
            settings = JsonSerializer.Deserialize<UserSettings>(
                Encoding.UTF8.GetString(plaintext), JsonOptions);
        }
        catch (JsonException)
        {
            return new SettingsLoadResult(new UserSettings(), SettingsIntegrity.Corrupt);
        }

        if (settings is null)
            return new SettingsLoadResult(new UserSettings(), SettingsIntegrity.Corrupt);

        // 파일은 정상인데 플래그가 없는 경우(구버전 업그레이드) 플래그를 보정한다
        if (!provisioned)
            _provisioningFlag.MarkProvisioned();

        return new SettingsLoadResult(settings, SettingsIntegrity.Ok);
    }

    /// <inheritdoc />
    /// <exception cref="SettingsTamperedException">설정이 삭제·변조된 경우.</exception>
    public UserSettings LoadSettings()
    {
        var result = LoadWithIntegrity();

        if (result.RequiresRecovery)
            throw new SettingsTamperedException(result.Integrity);

        return result.Settings;
    }

    public void SaveSettings(UserSettings settings)
    {
        var json = JsonSerializer.Serialize(settings, JsonOptions);
        var protectedBytes = _protector.Protect(Encoding.UTF8.GetBytes(json));

        _file.Write(protectedBytes);
        _provisioningFlag.MarkProvisioned();
    }
}
```

- [ ] **Step 6: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~ProtectedSettingsStoreTests"
```

기대 결과: **9개 테스트 모두 PASS.**

- [ ] **Step 7: 커밋**

```powershell
git add GameTimerPro/Data/ GameTimerPro/GameTimerPro.csproj Tests/
git commit -m "feat: DPAPI 암호화 + 프로비저닝 플래그 기반 설정 저장소 추가"
```

---

## Task 2: 기존 설정 마이그레이션

**Files:**
- Create: `GameTimerPro/Data/SettingsMigrator.cs`
- Test: `Tests/GameTimerPro.Tests/SettingsMigratorTests.cs`

**Interfaces:**
- Consumes: `ProtectedSettingsStore`, `ISettingsFile`, `IProvisioningFlag` (Task 1)
- Produces: `static MigrationResult SettingsMigrator.MigrateIfNeeded(string legacyJsonPath, ProtectedSettingsStore target, IProvisioningFlag flag)`
- Produces: `enum MigrationResult { NotNeeded, Migrated, LegacyUnreadable }`

**배경:** 기존 사용자는 `%AppData%\GameTimerPro\settings.json`에 평문 설정을 갖고 있다. 마이그레이션 없이 Task 1을 배포하면 모든 기존 사용자의 비밀번호가 사라진다.

- [ ] **Step 1: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/SettingsMigratorTests.cs`

```csharp
using System;
using System.IO;
using System.Text.Json;
using GameTimerPro.Data;
using GameTimerPro.Models;
using Xunit;

namespace GameTimerPro.Tests;

public class SettingsMigratorTests : IDisposable
{
    private readonly string _tempDirectory =
        Path.Combine(Path.GetTempPath(), "GameTimerProTests", Guid.NewGuid().ToString("N"));

    private sealed class InMemorySettingsFile : ISettingsFile
    {
        private byte[]? _data;
        public bool Exists => _data is not null;
        public byte[]? Read() => _data;
        public void Write(byte[] data) => _data = data;
    }

    private sealed class PassthroughProtector : ISettingsProtector
    {
        public byte[] Protect(byte[] plaintext) => plaintext;
        public byte[]? Unprotect(byte[] ciphertext) => ciphertext;
    }

    private sealed class InMemoryProvisioningFlag : IProvisioningFlag
    {
        public bool IsProvisioned { get; private set; }
        public void MarkProvisioned() => IsProvisioned = true;
    }

    public SettingsMigratorTests() => Directory.CreateDirectory(_tempDirectory);

    public void Dispose()
    {
        try { Directory.Delete(_tempDirectory, recursive: true); } catch { /* 정리 실패 무시 */ }
    }

    private string WriteLegacyFile(UserSettings settings)
    {
        var path = Path.Combine(_tempDirectory, "settings.json");
        File.WriteAllText(path, JsonSerializer.Serialize(settings));
        return path;
    }

    [Fact]
    public void MigrateIfNeeded_WithLegacyFile_CopiesSettingsIntoProtectedStore()
    {
        var legacyPath = WriteLegacyFile(new UserSettings
        {
            PasswordHash = "기존해시",
            DefaultTimerMinutes = 120
        });

        var flag = new InMemoryProvisioningFlag();
        var store = new ProtectedSettingsStore(
            new InMemorySettingsFile(), new PassthroughProtector(), flag);

        var result = SettingsMigrator.MigrateIfNeeded(legacyPath, store, flag);

        Assert.Equal(MigrationResult.Migrated, result);
        Assert.Equal("기존해시", store.LoadSettings().PasswordHash);
        Assert.Equal(120, store.LoadSettings().DefaultTimerMinutes);
    }

    [Fact]
    public void MigrateIfNeeded_WhenAlreadyProvisioned_DoesNothing()
    {
        var legacyPath = WriteLegacyFile(new UserSettings { PasswordHash = "예전해시" });

        var flag = new InMemoryProvisioningFlag();
        var store = new ProtectedSettingsStore(
            new InMemorySettingsFile(), new PassthroughProtector(), flag);

        store.SaveSettings(new UserSettings { PasswordHash = "새로운해시" });

        var result = SettingsMigrator.MigrateIfNeeded(legacyPath, store, flag);

        Assert.Equal(MigrationResult.NotNeeded, result);
        Assert.Equal("새로운해시", store.LoadSettings().PasswordHash);
    }

    [Fact]
    public void MigrateIfNeeded_WithNoLegacyFile_ReturnsNotNeeded()
    {
        var flag = new InMemoryProvisioningFlag();
        var store = new ProtectedSettingsStore(
            new InMemorySettingsFile(), new PassthroughProtector(), flag);

        var result = SettingsMigrator.MigrateIfNeeded(
            Path.Combine(_tempDirectory, "존재하지않음.json"), store, flag);

        Assert.Equal(MigrationResult.NotNeeded, result);
    }

    [Fact]
    public void MigrateIfNeeded_WithUnreadableLegacyFile_ReturnsLegacyUnreadable()
    {
        var path = Path.Combine(_tempDirectory, "settings.json");
        File.WriteAllText(path, "이건 JSON 이 아니다");

        var flag = new InMemoryProvisioningFlag();
        var store = new ProtectedSettingsStore(
            new InMemorySettingsFile(), new PassthroughProtector(), flag);

        var result = SettingsMigrator.MigrateIfNeeded(path, store, flag);

        Assert.Equal(MigrationResult.LegacyUnreadable, result);
    }

    [Fact]
    public void MigrateIfNeeded_RenamesLegacyFileSoItIsNotMigratedTwice()
    {
        var legacyPath = WriteLegacyFile(new UserSettings { PasswordHash = "기존해시" });

        var flag = new InMemoryProvisioningFlag();
        var store = new ProtectedSettingsStore(
            new InMemorySettingsFile(), new PassthroughProtector(), flag);

        SettingsMigrator.MigrateIfNeeded(legacyPath, store, flag);

        Assert.False(File.Exists(legacyPath));
        Assert.True(File.Exists(legacyPath + ".migrated"));
    }
}
```

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~SettingsMigratorTests"
```

기대 결과: **컴파일 오류** — `SettingsMigrator` 없음.

- [ ] **Step 3: 구현 작성**

`GameTimerPro/Data/SettingsMigrator.cs`

```csharp
using System;
using System.IO;
using System.Text.Json;
using GameTimerPro.Models;

namespace GameTimerPro.Data;

public enum MigrationResult
{
    /// <summary>마이그레이션할 것이 없거나 이미 완료되었다.</summary>
    NotNeeded,

    /// <summary>구버전 설정을 새 저장소로 옮겼다.</summary>
    Migrated,

    /// <summary>구버전 파일이 있으나 읽을 수 없었다.</summary>
    LegacyUnreadable
}

/// <summary>
/// v0.9 이하의 평문 <c>%AppData%\GameTimerPro\settings.json</c> 을
/// 보호된 저장소로 옮긴다. 옮긴 뒤에는 원본 파일 이름에 <c>.migrated</c> 를 붙여
/// 두 번 옮기지 않도록 한다.
/// </summary>
public static class SettingsMigrator
{
    /// <summary>구버전 설정 파일의 기본 경로.</summary>
    public static string DefaultLegacyPath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        "GameTimerPro",
        "settings.json");

    public static MigrationResult MigrateIfNeeded(
        string legacyJsonPath,
        ProtectedSettingsStore target,
        IProvisioningFlag provisioningFlag)
    {
        // 새 저장소가 이미 쓰이고 있으면 손대지 않는다
        if (provisioningFlag.IsProvisioned)
            return MigrationResult.NotNeeded;

        if (!File.Exists(legacyJsonPath))
            return MigrationResult.NotNeeded;

        UserSettings? legacy;

        try
        {
            var json = File.ReadAllText(legacyJsonPath);

            legacy = JsonSerializer.Deserialize<UserSettings>(
                json, new JsonSerializerOptions { PropertyNameCaseInsensitive = true });
        }
        catch (JsonException)
        {
            return MigrationResult.LegacyUnreadable;
        }
        catch (IOException)
        {
            return MigrationResult.LegacyUnreadable;
        }

        if (legacy is null)
            return MigrationResult.LegacyUnreadable;

        target.SaveSettings(legacy);

        try
        {
            File.Move(legacyJsonPath, legacyJsonPath + ".migrated", overwrite: true);
        }
        catch (IOException)
        {
            // 이름 변경에 실패해도 마이그레이션 자체는 성공했다.
            // 프로비저닝 플래그가 세워졌으므로 다음 실행에서 다시 옮기지 않는다.
        }

        return MigrationResult.Migrated;
    }
}
```

- [ ] **Step 4: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~SettingsMigratorTests"
```

기대 결과: **5개 테스트 모두 PASS.**

- [ ] **Step 5: 커밋**

```powershell
git add GameTimerPro/Data/SettingsMigrator.cs Tests/GameTimerPro.Tests/SettingsMigratorTests.cs
git commit -m "feat: 구버전 평문 설정을 보호된 저장소로 마이그레이션"
```

---

## Task 3: 복구 코드 생성과 검증

**Files:**
- Create: `GameTimerPro/Services/RecoveryCode.cs`
- Create: `GameTimerPro/Services/RecoveryGate.cs`
- Test: `Tests/GameTimerPro.Tests/RecoveryCodeTests.cs`
- Modify: `GameTimerPro/Models/UserSettings.cs`

**Interfaces:**
- Consumes: `PasswordManager` (Sprint 0), `PasswordGate` 패턴 (Sprint 0 Task 2)
- Produces:
  - `static string RecoveryCode.Generate()` — `"A3F9-K2M7-Q8XZ-4B6N"` 형식 (16문자 + 하이픈 3개)
  - `static string RecoveryCode.Normalize(string input)`
  - `sealed class RecoveryGate` — `TryRecover(string code)` → `bool`, `IsLockedOut`, `RemainingLockout`
  - `UserSettings.RecoveryCodeHash { get; set; }`

**설계:** 복구 코드는 오프라인 검증이므로 챌린지-응답이 필요 없다. 24자 알파벳에서 16자를 뽑아 **약 73비트**(24^16 ≈ 2^73.4)의 엔트로피를 확보하고, 앱은 해시만 저장한다. 백오프는 비밀번호보다 강하게(3회 자유, 이후 5분 고정) 건다.

혼동 문자(`0/O`, `1/I/L`, `2/Z`, `5/S`, `8/B`)를 제외한 32자 알파벳을 쓴다.

- [ ] **Step 1: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/RecoveryCodeTests.cs`

```csharp
using System;
using System.Collections.Generic;
using System.Linq;
using GameTimerPro.Services;
using Xunit;

namespace GameTimerPro.Tests;

public class RecoveryCodeTests
{
    private sealed class FakeClock
    {
        public DateTime UtcNow { get; private set; } = new(2026, 1, 1, 0, 0, 0, DateTimeKind.Utc);
        public void Advance(TimeSpan amount) => UtcNow += amount;
    }

    [Fact]
    public void Generate_ProducesFourGroupsOfFour()
    {
        var code = RecoveryCode.Generate();

        var groups = code.Split('-');

        Assert.Equal(4, groups.Length);
        Assert.All(groups, g => Assert.Equal(4, g.Length));
    }

    [Fact]
    public void Generate_UsesOnlyUnambiguousCharacters()
    {
        // 손으로 옮겨 적는 코드이므로 0/O, 1/I/L 같은 혼동 문자를 쓰지 않는다
        var forbidden = new[] { '0', 'O', '1', 'I', 'L', '2', 'Z', '5', 'S', '8', 'B' };

        for (var i = 0; i < 200; i++)
        {
            var code = RecoveryCode.Generate().Replace("-", "");

            Assert.All(code, c => Assert.DoesNotContain(c, forbidden));
        }
    }

    [Fact]
    public void Generate_ProducesDistinctCodes()
    {
        var codes = new HashSet<string>();

        for (var i = 0; i < 500; i++)
            codes.Add(RecoveryCode.Generate());

        Assert.Equal(500, codes.Count);
    }

    [Theory]
    [InlineData("a3f9-k2m7-q8xz-4b6n", "A3F9K2M7Q8XZ4B6N")]
    [InlineData("A3F9 K2M7 Q8XZ 4B6N", "A3F9K2M7Q8XZ4B6N")]
    [InlineData("  A3F9-K2M7-Q8XZ-4B6N  ", "A3F9K2M7Q8XZ4B6N")]
    [InlineData("A3F9K2M7Q8XZ4B6N", "A3F9K2M7Q8XZ4B6N")]
    public void Normalize_StripsSeparatorsAndUppercases(string input, string expected)
    {
        Assert.Equal(expected, RecoveryCode.Normalize(input));
    }

    [Fact]
    public void Normalize_HandlesNullAndEmpty()
    {
        Assert.Equal(string.Empty, RecoveryCode.Normalize(null!));
        Assert.Equal(string.Empty, RecoveryCode.Normalize("   "));
    }

    [Fact]
    public void RecoveryGate_AcceptsCorrectCodeRegardlessOfFormatting()
    {
        var code = RecoveryCode.Generate();
        var gate = new RecoveryGate(RecoveryCode.HashCode(code));

        // 사용자가 하이픈 없이, 소문자로 입력해도 통과해야 한다
        Assert.True(gate.TryRecover(code.Replace("-", "").ToLowerInvariant()));
    }

    [Fact]
    public void RecoveryGate_RejectsWrongCode()
    {
        var gate = new RecoveryGate(RecoveryCode.HashCode(RecoveryCode.Generate()));

        Assert.False(gate.TryRecover("AAAA-AAAA-AAAA-AAAA"));
    }

    [Fact]
    public void RecoveryGate_LocksOutAfterThreeFailures()
    {
        var clock = new FakeClock();
        var gate = new RecoveryGate(
            RecoveryCode.HashCode(RecoveryCode.Generate()), () => clock.UtcNow);

        for (var i = 0; i < 3; i++)
            Assert.False(gate.TryRecover("AAAA-AAAA-AAAA-AAAA"));

        Assert.True(gate.IsLockedOut);
        Assert.Equal(300, Math.Round(gate.RemainingLockout.TotalSeconds));
    }

    [Fact]
    public void RecoveryGate_WhileLockedOut_RejectsCorrectCode()
    {
        var clock = new FakeClock();
        var code = RecoveryCode.Generate();
        var gate = new RecoveryGate(RecoveryCode.HashCode(code), () => clock.UtcNow);

        for (var i = 0; i < 3; i++)
            gate.TryRecover("AAAA-AAAA-AAAA-AAAA");

        Assert.False(gate.TryRecover(code));
    }

    [Fact]
    public void RecoveryGate_AfterLockoutExpires_AcceptsCorrectCode()
    {
        var clock = new FakeClock();
        var code = RecoveryCode.Generate();
        var gate = new RecoveryGate(RecoveryCode.HashCode(code), () => clock.UtcNow);

        for (var i = 0; i < 3; i++)
            gate.TryRecover("AAAA-AAAA-AAAA-AAAA");

        clock.Advance(TimeSpan.FromSeconds(301));

        Assert.True(gate.TryRecover(code));
    }

    [Fact]
    public void RecoveryGate_WithEmptyHash_AlwaysRejects()
    {
        // 복구 코드가 발급되지 않은 상태에서 아무 코드나 통과하면 안 된다
        var gate = new RecoveryGate(null);

        Assert.False(gate.TryRecover("AAAA-AAAA-AAAA-AAAA"));
        Assert.False(gate.TryRecover(""));
    }
}
```

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~RecoveryCodeTests"
```

기대 결과: **컴파일 오류** — `RecoveryCode`, `RecoveryGate` 없음.

- [ ] **Step 3: 구현 작성**

`GameTimerPro/Services/RecoveryCode.cs`

```csharp
using System;
using System.Security.Cryptography;
using System.Text;

namespace GameTimerPro.Services;

/// <summary>
/// 부모가 비밀번호를 잊었을 때 사용하는 1회용 복구 코드.
/// 손으로 옮겨 적는 것을 전제로 혼동하기 쉬운 문자를 배제한다.
/// </summary>
public static class RecoveryCode
{
    /// <summary>0/O, 1/I/L, 2/Z, 5/S, 8/B 를 제외한 24자 알파벳.</summary>
    private const string Alphabet = "34679ACDEFGHJKMNPQRTVWXY";

    private const int GroupCount = 4;
    private const int GroupLength = 4;

    /// <summary>"A3F9-K2M7-Q8XZ-4B6N" 형식의 새 복구 코드를 만든다.</summary>
    public static string Generate()
    {
        var builder = new StringBuilder(GroupCount * GroupLength + GroupCount - 1);

        for (var group = 0; group < GroupCount; group++)
        {
            if (group > 0)
                builder.Append('-');

            for (var i = 0; i < GroupLength; i++)
                builder.Append(Alphabet[RandomNumberGenerator.GetInt32(Alphabet.Length)]);
        }

        return builder.ToString();
    }

    /// <summary>사용자 입력에서 하이픈·공백을 제거하고 대문자로 통일한다.</summary>
    public static string Normalize(string input)
    {
        if (string.IsNullOrWhiteSpace(input))
            return string.Empty;

        var builder = new StringBuilder(input.Length);

        foreach (var c in input)
        {
            if (char.IsLetterOrDigit(c))
                builder.Append(char.ToUpperInvariant(c));
        }

        return builder.ToString();
    }

    /// <summary>복구 코드를 저장용 해시로 변환한다. 원본은 저장하지 않는다.</summary>
    public static string HashCode(string code)
        => PasswordManager.HashPassword(Normalize(code));
}
```

`GameTimerPro/Services/RecoveryGate.cs`

```csharp
using System;

namespace GameTimerPro.Services;

/// <summary>
/// 복구 코드 검증. 비밀번호보다 강한 백오프를 적용한다
/// (3회 자유, 이후 실패마다 5분 고정 대기).
/// </summary>
public sealed class RecoveryGate
{
    /// <summary>대기 없이 허용되는 시도 횟수.</summary>
    public const int FreeAttempts = 3;

    private static readonly TimeSpan LockoutDuration = TimeSpan.FromMinutes(5);

    private readonly string? _codeHash;
    private readonly Func<DateTime> _utcNow;

    private int _failedAttempts;
    private DateTime _lockedOutUntilUtc = DateTime.MinValue;

    /// <param name="codeHash">발급된 복구 코드의 해시. null 이면 항상 거부한다.</param>
    /// <param name="utcNow">테스트 주입용 시계.</param>
    public RecoveryGate(string? codeHash, Func<DateTime>? utcNow = null)
    {
        _codeHash = codeHash;
        _utcNow = utcNow ?? (() => DateTime.UtcNow);
    }

    public int FailedAttempts => _failedAttempts;

    public TimeSpan RemainingLockout
    {
        get
        {
            var remaining = _lockedOutUntilUtc - _utcNow();
            return remaining > TimeSpan.Zero ? remaining : TimeSpan.Zero;
        }
    }

    public bool IsLockedOut => RemainingLockout > TimeSpan.Zero;

    /// <summary>복구 코드를 검증한다. 성공하면 true.</summary>
    public bool TryRecover(string? input)
    {
        if (IsLockedOut)
            return false;

        if (string.IsNullOrWhiteSpace(_codeHash))
            return false;      // 발급된 적 없음 → 항상 거부

        var normalized = RecoveryCode.Normalize(input ?? string.Empty);

        if (normalized.Length > 0 && PasswordManager.VerifyPassword(normalized, _codeHash))
        {
            _failedAttempts = 0;
            _lockedOutUntilUtc = DateTime.MinValue;
            return true;
        }

        _failedAttempts++;

        if (_failedAttempts >= FreeAttempts)
            _lockedOutUntilUtc = _utcNow().Add(LockoutDuration);

        return false;
    }
}
```

- [ ] **Step 4: `UserSettings`에 필드 추가**

`GameTimerPro/Models/UserSettings.cs`의 `EmergencyPasswordHash` 아래에 추가한다.

```csharp
    /// <summary>
    /// 1회용 복구 코드의 해시.
    /// 부모가 비밀번호를 잊었거나 설정이 변조되었을 때 해제에 사용한다.
    /// 사용되면 즉시 새 코드로 교체한다.
    /// </summary>
    public string? RecoveryCodeHash { get; set; }
```

- [ ] **Step 5: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~RecoveryCodeTests"
```

기대 결과: **14개 테스트 모두 PASS** (`Theory` 4건 포함).

- [ ] **Step 6: 커밋**

```powershell
git add GameTimerPro/Services/RecoveryCode.cs GameTimerPro/Services/RecoveryGate.cs `
        GameTimerPro/Models/UserSettings.cs Tests/GameTimerPro.Tests/RecoveryCodeTests.cs
git commit -m "feat: 1회용 오프라인 복구 코드 발급 및 검증"
```

---

## Task 4: 보안 이벤트 로그

**Files:**
- Create: `GameTimerPro/Models/SecurityEvent.cs`
- Create: `GameTimerPro/Data/ILogRepository.cs`
- Create: `GameTimerPro/Data/JsonlLogRepository.cs`
- Test: `Tests/GameTimerPro.Tests/JsonlLogRepositoryTests.cs`

**Interfaces:**
- Consumes: `ITimeSource` (Sprint 0 Task 9)
- Produces:
  - `enum SecurityEventType { TimerStarted, TimerPaused, TimerStopped, ScreenLocked, ScreenUnlocked, EmergencyUnlockUsed, RecoveryCodeUsed, PasswordFailed, ClockTamperDetected, SettingsTamperDetected, HookInstallFailed }`
  - `sealed record SecurityEvent(DateTime TimestampUtc, SecurityEventType Type, string? Detail)`
  - `interface ILogRepository { void Append(SecurityEvent e); IReadOnlyList<SecurityEvent> ReadAll(); IReadOnlyList<SecurityEvent> ReadSince(DateTime sinceUtc); }`
  - `sealed class JsonlLogRepository : ILogRepository`

**배경:** 명세서 2.6의 로그 기능이자, 부모가 "우회 시도가 있었는지" 확인하는 수단이다. Sprint 2의 리포트 기능이 이 데이터를 쓴다. append-only JSONL을 쓰는 이유는 중간이 잘려도 나머지 줄을 읽을 수 있기 때문이다.

- [ ] **Step 1: 실패하는 테스트 작성**

`Tests/GameTimerPro.Tests/JsonlLogRepositoryTests.cs`

```csharp
using System;
using System.IO;
using System.Linq;
using GameTimerPro.Data;
using GameTimerPro.Models;
using Xunit;

namespace GameTimerPro.Tests;

public class JsonlLogRepositoryTests : IDisposable
{
    private readonly string _logPath =
        Path.Combine(Path.GetTempPath(), "GameTimerProTests", $"{Guid.NewGuid():N}.jsonl");

    public JsonlLogRepositoryTests()
        => Directory.CreateDirectory(Path.GetDirectoryName(_logPath)!);

    public void Dispose()
    {
        try { File.Delete(_logPath); } catch { /* 정리 실패 무시 */ }
    }

    [Fact]
    public void ReadAll_OnMissingFile_ReturnsEmpty()
    {
        var repository = new JsonlLogRepository(_logPath);

        Assert.Empty(repository.ReadAll());
    }

    [Fact]
    public void Append_ThenReadAll_ReturnsEventsInOrder()
    {
        var repository = new JsonlLogRepository(_logPath);
        var start = new DateTime(2026, 3, 1, 9, 0, 0, DateTimeKind.Utc);

        repository.Append(new SecurityEvent(start, SecurityEventType.TimerStarted, "60분"));
        repository.Append(new SecurityEvent(start.AddHours(1), SecurityEventType.ScreenLocked, null));
        repository.Append(new SecurityEvent(start.AddHours(1).AddMinutes(2),
            SecurityEventType.ScreenUnlocked, null));

        var events = repository.ReadAll();

        Assert.Equal(3, events.Count);
        Assert.Equal(SecurityEventType.TimerStarted, events[0].Type);
        Assert.Equal("60분", events[0].Detail);
        Assert.Equal(SecurityEventType.ScreenUnlocked, events[2].Type);
    }

    [Fact]
    public void ReadAll_SkipsCorruptLinesInsteadOfThrowing()
    {
        var repository = new JsonlLogRepository(_logPath);
        var start = new DateTime(2026, 3, 1, 9, 0, 0, DateTimeKind.Utc);

        repository.Append(new SecurityEvent(start, SecurityEventType.TimerStarted, null));
        File.AppendAllText(_logPath, "이건 JSON 이 아니다\n");
        repository.Append(new SecurityEvent(start.AddMinutes(5), SecurityEventType.TimerStopped, null));

        var events = repository.ReadAll();

        Assert.Equal(2, events.Count);
    }

    [Fact]
    public void ReadSince_FiltersOlderEvents()
    {
        var repository = new JsonlLogRepository(_logPath);
        var start = new DateTime(2026, 3, 1, 9, 0, 0, DateTimeKind.Utc);

        repository.Append(new SecurityEvent(start, SecurityEventType.TimerStarted, null));
        repository.Append(new SecurityEvent(start.AddDays(3), SecurityEventType.TimerStarted, null));
        repository.Append(new SecurityEvent(start.AddDays(9), SecurityEventType.TimerStarted, null));

        var recent = repository.ReadSince(start.AddDays(2));

        Assert.Equal(2, recent.Count);
    }

    [Fact]
    public void Append_PreservesEventTypeAcrossRoundTrip()
    {
        var repository = new JsonlLogRepository(_logPath);

        foreach (var type in Enum.GetValues<SecurityEventType>())
            repository.Append(new SecurityEvent(DateTime.UtcNow, type, null));

        var readBack = repository.ReadAll().Select(e => e.Type).ToArray();

        Assert.Equal(Enum.GetValues<SecurityEventType>(), readBack);
    }

    [Fact]
    public void Append_WhenDirectoryMissing_CreatesIt()
    {
        var nestedPath = Path.Combine(
            Path.GetTempPath(), "GameTimerProTests", $"{Guid.NewGuid():N}", "events.jsonl");

        var repository = new JsonlLogRepository(nestedPath);
        repository.Append(new SecurityEvent(DateTime.UtcNow, SecurityEventType.TimerStarted, null));

        Assert.True(File.Exists(nestedPath));

        try { Directory.Delete(Path.GetDirectoryName(nestedPath)!, recursive: true); } catch { }
    }
}
```

- [ ] **Step 2: 테스트 실행하여 실패 확인**

```powershell
dotnet test --filter "FullyQualifiedName~JsonlLogRepositoryTests"
```

기대 결과: **컴파일 오류** — `SecurityEvent`, `JsonlLogRepository` 없음.

- [ ] **Step 3: 구현 작성**

`GameTimerPro/Models/SecurityEvent.cs`

```csharp
using System;

namespace GameTimerPro.Models;

/// <summary>기록 대상 보안 이벤트의 종류.</summary>
public enum SecurityEventType
{
    TimerStarted,
    TimerPaused,
    TimerResumed,
    TimerStopped,
    ScreenLocked,
    ScreenUnlocked,

    /// <summary>긴급 비밀번호로 해제되었다.</summary>
    EmergencyUnlockUsed,

    /// <summary>복구 코드로 해제되었다.</summary>
    RecoveryCodeUsed,

    /// <summary>비밀번호 입력에 실패했다.</summary>
    PasswordFailed,

    /// <summary>시스템 시계 조작이 감지되었다.</summary>
    ClockTamperDetected,

    /// <summary>설정 파일 삭제·변조가 감지되었다.</summary>
    SettingsTamperDetected,

    /// <summary>입력 차단 훅 설치에 실패했다.</summary>
    HookInstallFailed
}

/// <summary>단일 보안 이벤트. 시각은 항상 UTC 로 저장한다.</summary>
public sealed record SecurityEvent(DateTime TimestampUtc, SecurityEventType Type, string? Detail);
```

`GameTimerPro/Data/ILogRepository.cs`

```csharp
using System;
using System.Collections.Generic;
using GameTimerPro.Models;

namespace GameTimerPro.Data;

/// <summary>보안 이벤트 로그 저장소.</summary>
public interface ILogRepository
{
    void Append(SecurityEvent securityEvent);

    IReadOnlyList<SecurityEvent> ReadAll();

    IReadOnlyList<SecurityEvent> ReadSince(DateTime sinceUtc);
}
```

`GameTimerPro/Data/JsonlLogRepository.cs`

```csharp
using System;
using System.Collections.Generic;
using System.IO;
using System.Text.Json;
using GameTimerPro.Models;

namespace GameTimerPro.Data;

/// <summary>
/// 한 줄에 이벤트 하나씩 기록하는 append-only 로그.
/// 파일 중간이 잘려도 나머지 줄은 그대로 읽을 수 있다.
/// 로그 기록 실패가 앱 동작을 막아서는 안 되므로 예외를 밖으로 던지지 않는다.
/// </summary>
public sealed class JsonlLogRepository : ILogRepository
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = false,
        PropertyNameCaseInsensitive = true
    };

    private readonly string _filePath;
    private readonly object _writeLock = new();

    /// <summary>기본 경로는 <c>%ProgramData%\GameTimerPro\events.jsonl</c>.</summary>
    public JsonlLogRepository(string? filePath = null)
        => _filePath = filePath ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
            "GameTimerPro",
            "events.jsonl");

    public void Append(SecurityEvent securityEvent)
    {
        try
        {
            var directory = Path.GetDirectoryName(_filePath);

            if (!string.IsNullOrEmpty(directory))
                Directory.CreateDirectory(directory);

            var line = JsonSerializer.Serialize(securityEvent, JsonOptions);

            lock (_writeLock)
            {
                File.AppendAllText(_filePath, line + Environment.NewLine);
            }
        }
        catch (IOException)
        {
            // 로그를 못 남겨도 앱은 계속 동작해야 한다
        }
        catch (UnauthorizedAccessException)
        {
            // 위와 동일
        }
    }

    public IReadOnlyList<SecurityEvent> ReadAll()
    {
        var events = new List<SecurityEvent>();

        if (!File.Exists(_filePath))
            return events;

        string[] lines;

        try
        {
            lines = File.ReadAllLines(_filePath);
        }
        catch (IOException)
        {
            return events;
        }

        foreach (var line in lines)
        {
            if (string.IsNullOrWhiteSpace(line))
                continue;

            try
            {
                var parsed = JsonSerializer.Deserialize<SecurityEvent>(line, JsonOptions);

                if (parsed is not null)
                    events.Add(parsed);
            }
            catch (JsonException)
            {
                // 깨진 줄은 건너뛴다
            }
        }

        return events;
    }

    public IReadOnlyList<SecurityEvent> ReadSince(DateTime sinceUtc)
    {
        var result = new List<SecurityEvent>();

        foreach (var e in ReadAll())
        {
            if (e.TimestampUtc >= sinceUtc)
                result.Add(e);
        }

        return result;
    }
}
```

- [ ] **Step 4: 테스트 실행하여 통과 확인**

```powershell
dotnet test --filter "FullyQualifiedName~JsonlLogRepositoryTests"
```

기대 결과: **6개 테스트 모두 PASS.**

- [ ] **Step 5: 커밋**

```powershell
git add GameTimerPro/Models/SecurityEvent.cs GameTimerPro/Data/ILogRepository.cs `
        GameTimerPro/Data/JsonlLogRepository.cs Tests/GameTimerPro.Tests/JsonlLogRepositoryTests.cs
git commit -m "feat: append-only 보안 이벤트 로그 저장소 추가"
```

---

## Task 5: 복구 UI와 변조 감지 시 복구 모드 진입

**Files:**
- Create: `GameTimerPro/Views/RecoveryCodeDisplayDialog.xaml(.cs)`
- Create: `GameTimerPro/Views/RecoveryDialog.xaml(.cs)`
- Modify: `GameTimerPro/App.xaml.cs`
- Modify: `GameTimerPro/Views/SettingsWindow.xaml(.cs)`
- Modify: `GameTimerPro/Views/LockScreen.xaml(.cs)`

**Interfaces:**
- Consumes: `RecoveryCode`, `RecoveryGate` (Task 3), `ProtectedSettingsStore` (Task 1), `SettingsMigrator` (Task 2), `JsonlLogRepository` (Task 4)
- Produces:
  - `RecoveryCodeDisplayDialog(string code)` — 코드를 보여주고 인쇄/클립보드 복사 제공
  - `RecoveryDialog(RecoveryGate gate)` — `RecoveredNewPassword { get; }`, 성공 시 `DialogResult = true`

- [ ] **Step 1: 복구 코드 표시 창 작성**

`GameTimerPro/Views/RecoveryCodeDisplayDialog.xaml`

```xml
<Window x:Class="GameTimerPro.Views.RecoveryCodeDisplayDialog"
        xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="복구 코드"
        Height="380" Width="520"
        WindowStartupLocation="CenterOwner"
        ResizeMode="NoResize">

    <Grid Margin="30">
        <Grid.RowDefinitions>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="*"/>
            <RowDefinition Height="Auto"/>
        </Grid.RowDefinitions>

        <TextBlock Grid.Row="0"
                   Text="복구 코드를 안전한 곳에 보관하세요"
                   FontSize="18" FontWeight="SemiBold"
                   Foreground="#2C3E50"/>

        <TextBlock Grid.Row="1"
                   TextWrapping="Wrap"
                   Margin="0,10,0,20"
                   Foreground="#7F8C8D"
                   Text="비밀번호를 잊었거나 설정이 손상된 경우, 이 코드로만 잠금을 해제할 수 있습니다. 코드는 지금 화면에서만 확인할 수 있으며 한 번 사용하면 새 코드가 발급됩니다."/>

        <Border Grid.Row="2"
                Background="#ECF0F1"
                BorderBrush="#BDC3C7"
                BorderThickness="1"
                CornerRadius="6"
                Padding="20">
            <TextBox x:Name="CodeText"
                     IsReadOnly="True"
                     BorderThickness="0"
                     Background="Transparent"
                     FontFamily="Consolas"
                     FontSize="26"
                     FontWeight="Bold"
                     TextAlignment="Center"
                     Foreground="#2C3E50"/>
        </Border>

        <CheckBox x:Name="ConfirmSaved"
                  Grid.Row="3"
                  Margin="0,20,0,0"
                  VerticalAlignment="Top"
                  Content="코드를 안전한 곳에 기록했습니다"
                  Checked="ConfirmSaved_Changed"
                  Unchecked="ConfirmSaved_Changed"/>

        <StackPanel Grid.Row="4" Orientation="Horizontal" HorizontalAlignment="Right">
            <Button Content="클립보드에 복사" Width="130" Height="36" Margin="5"
                    Click="CopyButton_Click"/>
            <Button x:Name="CloseButton"
                    Content="확인" Width="100" Height="36" Margin="5"
                    IsEnabled="False"
                    Click="CloseButton_Click"/>
        </StackPanel>
    </Grid>
</Window>
```

`GameTimerPro/Views/RecoveryCodeDisplayDialog.xaml.cs`

```csharp
using System.Windows;

namespace GameTimerPro.Views;

/// <summary>
/// 새로 발급된 복구 코드를 표시한다.
/// 사용자가 "기록했습니다"를 체크해야만 닫을 수 있다.
/// </summary>
public partial class RecoveryCodeDisplayDialog : Window
{
    private readonly string _code;

    public RecoveryCodeDisplayDialog(string code)
    {
        InitializeComponent();

        _code = code;
        CodeText.Text = code;
    }

    private void ConfirmSaved_Changed(object sender, RoutedEventArgs e)
        => CloseButton.IsEnabled = ConfirmSaved.IsChecked == true;

    private void CopyButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            System.Windows.Clipboard.SetText(_code);
            MessageBox.Show("복구 코드를 복사했습니다.", "복사 완료",
                MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (System.Runtime.InteropServices.ExternalException)
        {
            MessageBox.Show("클립보드를 사용할 수 없습니다. 코드를 직접 적어주세요.", "복사 실패",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    private void CloseButton_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = true;
        Close();
    }
}
```

- [ ] **Step 2: 복구 입력 창 작성**

`GameTimerPro/Views/RecoveryDialog.xaml`

```xml
<Window x:Class="GameTimerPro.Views.RecoveryDialog"
        xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="복구 코드로 해제"
        Height="420" Width="500"
        WindowStartupLocation="CenterOwner"
        ResizeMode="NoResize"
        Topmost="True">

    <Grid Margin="30">
        <Grid.RowDefinitions>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="*"/>
            <RowDefinition Height="Auto"/>
        </Grid.RowDefinitions>

        <TextBlock Grid.Row="0" Text="복구 코드로 해제"
                   FontSize="18" FontWeight="SemiBold" Foreground="#2C3E50"/>

        <TextBlock Grid.Row="1" Margin="0,10,0,15" TextWrapping="Wrap" Foreground="#7F8C8D"
                   Text="설치할 때 발급받은 복구 코드를 입력하세요. 해제 후 새 비밀번호를 설정합니다."/>

        <TextBox x:Name="CodeInput" Grid.Row="2" Height="42"
                 FontFamily="Consolas" FontSize="20" TextAlignment="Center"
                 VerticalContentAlignment="Center"
                 KeyDown="CodeInput_KeyDown"/>

        <TextBlock Grid.Row="3" Margin="0,20,0,5" Text="새 비밀번호 (4자 이상)" Foreground="#2C3E50"/>

        <PasswordBox x:Name="NewPassword" Grid.Row="4" Height="38" FontSize="16"
                     VerticalContentAlignment="Center"/>

        <TextBlock x:Name="ErrorMessage" Grid.Row="5" Margin="0,12,0,0"
                   Foreground="#E74C3C" TextWrapping="Wrap" VerticalAlignment="Top"/>

        <StackPanel Grid.Row="6" Orientation="Horizontal" HorizontalAlignment="Right">
            <Button Content="해제" Width="100" Height="36" Margin="5"
                    IsDefault="True" Click="RecoverButton_Click"/>
            <Button Content="취소" Width="100" Height="36" Margin="5"
                    IsCancel="True" Click="CancelButton_Click"/>
        </StackPanel>
    </Grid>
</Window>
```

`GameTimerPro/Views/RecoveryDialog.xaml.cs`

```csharp
using System;
using System.Windows;
using GameTimerPro.Services;

namespace GameTimerPro.Views;

/// <summary>
/// 복구 코드를 검증하고 새 비밀번호를 받는다.
/// 검증은 <see cref="RecoveryGate"/>가 수행하며 이 창은 결과 표시만 한다.
/// </summary>
public partial class RecoveryDialog : Window
{
    private readonly RecoveryGate _gate;

    /// <summary>해제에 성공한 경우 사용자가 입력한 새 비밀번호.</summary>
    public string NewPasswordValue { get; private set; } = string.Empty;

    public RecoveryDialog(RecoveryGate gate)
    {
        InitializeComponent();

        _gate = gate ?? throw new ArgumentNullException(nameof(gate));
        Loaded += (_, _) => CodeInput.Focus();
    }

    private void RecoverButton_Click(object sender, RoutedEventArgs e) => TryRecover();

    private void CodeInput_KeyDown(object sender, System.Windows.Input.KeyEventArgs e)
    {
        if (e.Key == System.Windows.Input.Key.Enter)
            NewPassword.Focus();
    }

    private void TryRecover()
    {
        if (_gate.IsLockedOut)
        {
            ShowLockout();
            return;
        }

        if (!PasswordManager.ValidatePassword(NewPassword.Password, out var passwordError))
        {
            ErrorMessage.Text = passwordError;
            return;
        }

        if (!_gate.TryRecover(CodeInput.Text))
        {
            CodeInput.Clear();
            CodeInput.Focus();

            ErrorMessage.Text = _gate.IsLockedOut
                ? LockoutText()
                : $"복구 코드가 올바르지 않습니다. ({RecoveryGate.FreeAttempts - _gate.FailedAttempts}회 남음)";

            return;
        }

        NewPasswordValue = NewPassword.Password;
        DialogResult = true;
        Close();
    }

    private void ShowLockout() => ErrorMessage.Text = LockoutText();

    private string LockoutText()
        => $"연속 실패로 {(int)Math.Ceiling(_gate.RemainingLockout.TotalMinutes)}분 후에 다시 시도할 수 있습니다.";

    private void CancelButton_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = false;
        Close();
    }
}
```

- [ ] **Step 3: `LockScreen`에 복구 진입점 추가**

`GameTimerPro/Views/LockScreen.xaml`의 `ErrorMessage` TextBlock 아래에 버튼을 추가한다.

```xml
            <Button x:Name="RecoveryButton"
                    Content="복구 코드로 해제"
                    Width="300" Height="34"
                    Margin="0,15,0,0"
                    Background="Transparent"
                    Foreground="#95A5A6"
                    BorderBrush="#7F8C8D"
                    BorderThickness="1"
                    Cursor="Hand"
                    Click="RecoveryButton_Click"/>
```

`GameTimerPro/Views/LockScreen.xaml.cs`에 필드·이벤트·핸들러를 추가한다.

```csharp
    /// <summary>복구 코드 검증기. null 이면 복구 버튼을 숨긴다.</summary>
    private RecoveryGate? _recoveryGate;

    /// <summary>복구 코드로 해제되었을 때 새 비밀번호와 함께 발생한다.</summary>
    public event EventHandler<string>? RecoveredWithNewPassword;

    /// <summary>LockManager 가 복구 기능을 활성화할 때 호출한다.</summary>
    public void EnableRecovery(RecoveryGate gate)
    {
        _recoveryGate = gate;
        RecoveryButton.Visibility = Visibility.Visible;
    }

    private void RecoveryButton_Click(object sender, RoutedEventArgs e)
    {
        if (_recoveryGate is null)
            return;

        var dialog = new RecoveryDialog(_recoveryGate) { Owner = this };

        if (dialog.ShowDialog() != true)
            return;

        _unlocked = true;
        RecoveredWithNewPassword?.Invoke(this, dialog.NewPasswordValue);
        UnlockSuccessful?.Invoke(this, EventArgs.Empty);
        Close();
    }
```

생성자 끝에 기본 숨김 처리를 추가한다.

```csharp
        RecoveryButton.Visibility = Visibility.Collapsed;
```

- [ ] **Step 4: `App.xaml.cs`가 무결성을 검사하고 복구 모드로 진입하도록 수정**

Sprint 0에서 만든 `OnStartup`의 설정 로드 부분을 교체한다.

```csharp
        var provisioningFlag = new RegistryProvisioningFlag();
        var settingsRepository = new ProtectedSettingsStore(provisioningFlag: provisioningFlag);
        var logRepository = new JsonlLogRepository();

        // 구버전 평문 설정이 있으면 옮겨온다
        SettingsMigrator.MigrateIfNeeded(
            SettingsMigrator.DefaultLegacyPath, settingsRepository, provisioningFlag);

        var loadResult = settingsRepository.LoadWithIntegrity();

        if (loadResult.RequiresRecovery)
        {
            logRepository.Append(new SecurityEvent(
                DateTime.UtcNow,
                SecurityEventType.SettingsTamperDetected,
                loadResult.Integrity.ToString()));

            if (!RunRecoveryFlow(settingsRepository, logRepository))
            {
                Shutdown();
                return;
            }

            loadResult = settingsRepository.LoadWithIntegrity();
        }

        var settings = loadResult.Settings;
```

그리고 메서드를 추가한다.

```csharp
    /// <summary>
    /// 설정 변조가 감지되었을 때의 복구 흐름.
    /// 복구 코드로 해제하면 새 비밀번호를 받아 설정을 다시 만든다.
    /// 실패하면 false 를 반환하고 앱은 종료된다(fail-closed).
    /// </summary>
    private static bool RunRecoveryFlow(
        ProtectedSettingsStore settingsRepository,
        ILogRepository logRepository)
    {
        System.Windows.MessageBox.Show(
            "설정이 삭제되었거나 손상되었습니다.\n" +
            "복구 코드를 입력해야 프로그램을 사용할 수 있습니다.",
            "복구 필요",
            MessageBoxButton.OK,
            MessageBoxImage.Warning);

        // 설정이 사라졌으므로 복구 코드 해시도 함께 사라졌다.
        // HKLM 에 백업해 둔 해시를 사용한다(Task 6 에서 기록).
        var backupHash = RegistryRecoveryBackup.ReadRecoveryHash();

        if (string.IsNullOrWhiteSpace(backupHash))
        {
            System.Windows.MessageBox.Show(
                "복구 코드 정보를 찾을 수 없습니다.\n" +
                "프로그램을 다시 설치해야 합니다.",
                "복구 불가",
                MessageBoxButton.OK,
                MessageBoxImage.Error);

            return false;
        }

        var gate = new RecoveryGate(backupHash);
        var dialog = new Views.RecoveryDialog(gate);

        if (dialog.ShowDialog() != true)
            return false;

        var newCode = RecoveryCode.Generate();

        settingsRepository.SaveSettings(new UserSettings
        {
            PasswordHash = PasswordManager.HashPassword(dialog.NewPasswordValue),
            RecoveryCodeHash = RecoveryCode.HashCode(newCode)
        });

        RegistryRecoveryBackup.WriteRecoveryHash(RecoveryCode.HashCode(newCode));

        logRepository.Append(new SecurityEvent(
            DateTime.UtcNow, SecurityEventType.RecoveryCodeUsed, "설정 변조 복구"));

        new Views.RecoveryCodeDisplayDialog(newCode).ShowDialog();

        return true;
    }
```

파일 상단 `using`에 아래를 추가한다.

```csharp
using GameTimerPro.Models;
```

- [ ] **Step 5: `RegistryRecoveryBackup` 작성**

`GameTimerPro/Data/RegistryRecoveryBackup.cs`

```csharp
using Microsoft.Win32;

namespace GameTimerPro.Data;

/// <summary>
/// 복구 코드 해시를 <c>HKLM\SOFTWARE\GameTimerPro</c> 에 이중 보관한다.
/// 설정 파일이 삭제되어도 복구 경로가 남아야 하기 때문이다.
/// HKLM 쓰기에는 관리자 권한이 필요하다.
/// </summary>
public static class RegistryRecoveryBackup
{
    private const string KeyPath = @"SOFTWARE\GameTimerPro";
    private const string ValueName = "RecoveryHash";

    public static string? ReadRecoveryHash()
    {
        using var key = Registry.LocalMachine.OpenSubKey(KeyPath, writable: false);
        return key?.GetValue(ValueName) as string;
    }

    public static void WriteRecoveryHash(string hash)
    {
        try
        {
            using var key = Registry.LocalMachine.CreateSubKey(KeyPath, writable: true);
            key?.SetValue(ValueName, hash, RegistryValueKind.String);
        }
        catch (System.UnauthorizedAccessException)
        {
            // 관리자 권한 없이 실행 중이면 백업할 수 없다.
            // 인스톨러가 최초 설정 시 기록하므로 통상은 문제가 없다.
        }
        catch (System.Security.SecurityException)
        {
            // 위와 동일
        }
    }
}
```

- [ ] **Step 6: `SettingsWindow`에 복구 코드 발급·재발급 및 긴급 비밀번호 추가**

`GameTimerPro/Views/SettingsWindow.xaml`의 비밀번호 섹션에 버튼 두 개를 추가한다.

```xml
            <Button x:Name="SetEmergencyPasswordButton"
                    Content="긴급 비밀번호 설정"
                    Height="34" Margin="0,8,0,0"
                    Click="SetEmergencyPasswordButton_Click"/>

            <Button x:Name="RegenerateRecoveryButton"
                    Content="복구 코드 재발급"
                    Height="34" Margin="0,8,0,0"
                    Click="RegenerateRecoveryButton_Click"/>
```

`GameTimerPro/Views/SettingsWindow.xaml.cs`에 핸들러를 추가한다.

```csharp
    private void SetEmergencyPasswordButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new PasswordSetupDialog { Owner = this };

        if (dialog.ShowDialog() != true)
            return;

        _settings.EmergencyPasswordHash = PasswordManager.HashPassword(dialog.Password);
        _repository.SaveSettings(_settings);

        System.Windows.MessageBox.Show(
            "긴급 비밀번호가 설정되었습니다.\n잠금 화면에서 기본 비밀번호 대신 사용할 수 있습니다.",
            "설정 완료", MessageBoxButton.OK, MessageBoxImage.Information);
    }

    private void RegenerateRecoveryButton_Click(object sender, RoutedEventArgs e)
    {
        var confirm = System.Windows.MessageBox.Show(
            "새 복구 코드를 발급하면 기존 코드는 사용할 수 없습니다.\n계속하시겠습니까?",
            "복구 코드 재발급", MessageBoxButton.YesNo, MessageBoxImage.Question);

        if (confirm != MessageBoxResult.Yes)
            return;

        var code = RecoveryCode.Generate();
        var hash = RecoveryCode.HashCode(code);

        _settings.RecoveryCodeHash = hash;
        _repository.SaveSettings(_settings);
        Data.RegistryRecoveryBackup.WriteRecoveryHash(hash);

        new RecoveryCodeDisplayDialog(code) { Owner = this }.ShowDialog();
    }
```

`SetPasswordButton_Click`에서 최초 비밀번호 설정 시 복구 코드도 함께 발급하도록 수정한다. 기존 `LoadSettings();` 호출 바로 앞에 추가한다.

```csharp
            // 복구 코드가 아직 없으면 이번에 함께 발급한다
            if (string.IsNullOrWhiteSpace(_settings.RecoveryCodeHash))
            {
                var recoveryCode = RecoveryCode.Generate();
                var recoveryHash = RecoveryCode.HashCode(recoveryCode);

                _settings.RecoveryCodeHash = recoveryHash;
                _repository.SaveSettings(_settings);
                Data.RegistryRecoveryBackup.WriteRecoveryHash(recoveryHash);

                new RecoveryCodeDisplayDialog(recoveryCode) { Owner = this }.ShowDialog();
            }
```

`SettingsWindow` 생성자의 `_repository = new SettingsRepository();`를 아래로 교체한다.

```csharp
        _repository = new ProtectedSettingsStore();
```

필드 타입도 `private readonly ISettingsRepository _repository;`로 바꾼다.

- [ ] **Step 7: `LockManager`가 복구 기능을 활성화하도록 수정**

`LockScreen` 메서드 시그니처에 복구 해시를 추가한다.

```csharp
    public void LockScreen(
        string? passwordHash,
        string? customMessage = null,
        string? emergencyHash = null,
        string? recoveryCodeHash = null)
```

필드를 추가하고 `_recoveryCodeHash = recoveryCodeHash;`를 대입한 뒤, `CreateLockWindows`에서 주 창을 만든 직후에 활성화한다.

```csharp
                    if (!string.IsNullOrWhiteSpace(_recoveryCodeHash))
                        primaryWindow.EnableRecovery(new RecoveryGate(_recoveryCodeHash));

                    primaryWindow.RecoveredWithNewPassword += (_, newPassword) =>
                        RecoveredWithNewPassword?.Invoke(this, newPassword);
```

클래스에 이벤트를 추가한다.

```csharp
    /// <summary>복구 코드로 해제되었을 때 새 비밀번호와 함께 발생한다.</summary>
    public event EventHandler<string>? RecoveredWithNewPassword;
```

- [ ] **Step 8: `MainViewModel`이 복구 결과를 반영하고 이벤트를 기록하도록 수정**

생성자에 로그 저장소를 주입받는 매개변수를 추가한다.

```csharp
    public MainViewModel(
        NotificationManager? notificationManager = null,
        IPasswordPrompt? passwordPrompt = null,
        ISettingsRepository? settingsRepository = null,
        IUiDispatcher? uiDispatcher = null,
        LockManager? lockManager = null,
        ILogRepository? logRepository = null)
```

필드 `private readonly ILogRepository _logRepository;`를 추가하고 `_logRepository = logRepository ?? new JsonlLogRepository();`로 초기화한다.

생성자 이벤트 구독부에 추가한다.

```csharp
        _lockManager.RecoveredWithNewPassword += (_, newPassword) => _uiDispatcher.Invoke(() =>
        {
            Settings.PasswordHash = PasswordManager.HashPassword(newPassword);
            _settingsRepository.SaveSettings(Settings);

            Log(SecurityEventType.RecoveryCodeUsed, "잠금 화면에서 복구");
        });
```

로깅 헬퍼와 이벤트 연결을 추가한다.

```csharp
    private void Log(SecurityEventType type, string? detail = null)
        => _logRepository.Append(new SecurityEvent(DateTime.UtcNow, type, detail));
```

그리고 각 지점에 호출을 넣는다.

| 위치 | 호출 |
|---|---|
| `StartTimer` 끝 | `Log(SecurityEventType.TimerStarted, $"{SelectedMinutes}분");` |
| `PauseTimer` 성공 후 | `Log(SecurityEventType.TimerPaused);` |
| `ResumeTimer` 끝 | `Log(SecurityEventType.TimerResumed);` |
| `StopTimer` 성공 후 | `Log(SecurityEventType.TimerStopped);` |
| `OnTimeExpired` 안 | `Log(SecurityEventType.ScreenLocked);` |
| `OnScreenUnlocked` 안 | `Log(SecurityEventType.ScreenUnlocked);` |
| `ClockTamperDetected` 핸들러 | `Log(SecurityEventType.ClockTamperDetected);` |
| `HookInstallFailed` 핸들러 | `Log(SecurityEventType.HookInstallFailed, message);` |

`OnTimeExpired`의 `LockScreen` 호출에 복구 해시를 추가한다.

```csharp
            _lockManager.LockScreen(
                Settings.PasswordHash,
                Settings.LockScreenMessage,
                Settings.EmergencyPasswordHash,
                Settings.RecoveryCodeHash);
```

- [ ] **Step 9: 빌드 및 전체 테스트**

```powershell
dotnet build
dotnet test
```

기대 결과: 빌드 성공, 전체 테스트 PASS (Sprint 0의 48개 + Sprint 1의 34개 = **82개**).

Sprint 0의 `MainViewModelTests`가 깨지면 새 생성자 매개변수 때문이다. `CreateViewModel` 헬퍼에 `logRepository: new JsonlLogRepository(Path.Combine(Path.GetTempPath(), $"{Guid.NewGuid():N}.jsonl"))`를 넘기도록 수정한다.

- [ ] **Step 10: 수동 검증**

**관리자 권한으로** 실행해야 HKLM 쓰기가 된다.

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 깨끗한 상태에서 실행 → 비밀번호 설정 | 복구 코드 표시 창이 뜨고, 체크 전까지 확인 버튼 비활성 |
| 2 | 복구 코드를 메모 | — |
| 3 | 프로그램 종료 후 `%ProgramData%\GameTimerPro\settings.dat` **삭제** | — |
| 4 | 다시 실행 | **"설정이 삭제되었거나 손상되었습니다"** 경고 → 복구 코드 입력 창 |
| 5 | 틀린 코드 3회 입력 | "연속 실패로 5분 후에 다시 시도할 수 있습니다." |
| 6 | 프로그램 재실행 후 올바른 코드 + 새 비밀번호 입력 | 해제되고 **새 복구 코드**가 표시됨 |
| 7 | 새 비밀번호로 타이머 일시정지 시도 | 정상 동작 |
| 8 | `%ProgramData%\GameTimerPro\events.jsonl` 확인 | `SettingsTamperDetected`, `RecoveryCodeUsed` 기록 존재 |
| 9 | `settings.dat`를 메모장으로 열기 | 이진 데이터로 읽을 수 없음 |
| 10 | 구버전 `%AppData%\GameTimerPro\settings.json`을 만들어 두고 실행 | 설정이 이관되고 원본이 `.migrated`로 바뀜 |

- [ ] **Step 11: 커밋**

```powershell
git add GameTimerPro/Views/ GameTimerPro/App.xaml.cs GameTimerPro/Data/RegistryRecoveryBackup.cs `
        GameTimerPro/Services/LockManager.cs GameTimerPro/ViewModels/MainViewModel.cs Tests/
git commit -m "feat: 설정 변조 감지 시 복구 코드 기반 복구 모드 진입 (P0-2)"
```

---

## Task 6: 인스톨러와 계정 분리 안내

**Files:**
- Create: `installer/GameTimerPro.iss`
- Create: `installer/README.md`
- Create: `docs/사용자-설치-가이드.md`

**Interfaces:**
- Consumes: `publish.ps1` 산출물 (Sprint 0 Task 1), `HKLM\SOFTWARE\GameTimerPro` (Task 1)
- Produces: `installer/Output/PCTimerSetup-0.10.0.exe`

**배경:** `%ProgramData%`의 ACL을 조여야 자녀 표준 계정에서 설정 파일을 지울 수 없다. 이건 앱이 아니라 **인스톨러가 관리자 권한으로** 해야 하는 일이다.

- [ ] **Step 1: Inno Setup 스크립트 작성**

`installer/GameTimerPro.iss`

```ini
; PC Timer 인스톨러
; 빌드 전제: 프로젝트 루트에서 .\publish.ps1 을 실행해
;            publish\win-x64\GameTimerPro.exe 가 생성되어 있어야 한다.

#define AppName "PC Timer"
#define AppVersion "0.10.0"
#define AppPublisher "GameTimerPro"
#define AppExeName "GameTimerPro.exe"

[Setup]
AppId={{8F3A2C41-7D9E-4B62-A1F5-9C0E4D7B3A88}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
OutputDir=Output
OutputBaseFilename=PCTimerSetup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

; 관리자 권한이 반드시 필요하다.
; Program Files 설치, ProgramData ACL 조정, HKLM 기록에 모두 필요하다.
PrivilegesRequired=admin
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible

[Languages]
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"

[Files]
Source: "..\publish\win-x64\{#AppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\publish\win-x64\*.dll";         DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\docs\사용자-설치-가이드.md";     DestDir: "{app}"; Flags: ignoreversion isreadme

[Icons]
Name: "{group}\{#AppName}";        Filename: "{app}\{#AppExeName}"
Name: "{group}\{#AppName} 제거";   Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}";  Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "바탕 화면에 바로 가기 만들기"; GroupDescription: "추가 아이콘:"

[Dirs]
; 설정 저장 폴더를 만들고 권한을 조인다.
; 기본 ProgramData 는 Users 에게 쓰기 권한을 주므로 자녀가 파일을 지울 수 있다.
; Users 를 읽기 전용으로 낮추고, 쓰기는 Administrators 와 SYSTEM 에만 허용한다.
Name: "{commonappdata}\GameTimerPro"; Permissions: users-readexec admins-full

[Registry]
; 프로비저닝 플래그를 미리 세운다.
; 이후 설정 파일이 사라지면 앱이 "첫 실행"이 아니라 "변조"로 판정한다.
Root: HKLM; Subkey: "SOFTWARE\GameTimerPro"; ValueType: dword; ValueName: "Provisioned"; \
    ValueData: 1; Flags: uninsdeletekey

[Run]
Filename: "{app}\{#AppExeName}"; Description: "{#AppName} 실행"; \
    Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{commonappdata}\GameTimerPro"

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    MsgBox(
      '설치가 완료되었습니다.' + #13#10 + #13#10 +
      '[중요] 자녀용 Windows 계정을 따로 만들어 주세요.' + #13#10 + #13#10 +
      '부모 계정은 "관리자", 자녀 계정은 "표준 사용자"로 설정해야' + #13#10 +
      '자녀가 프로그램을 종료하거나 설정을 지울 수 없습니다.' + #13#10 + #13#10 +
      '설정 방법: 설정 > 계정 > 가족 및 다른 사용자 > 계정 추가' + #13#10 + #13#10 +
      '첫 실행 시 표시되는 복구 코드는 반드시 종이에 적어 보관하세요.',
      mbInformation, MB_OK);
  end;
end;
```

- [ ] **Step 2: 인스톨러 빌드 안내 작성**

`installer/README.md`

```markdown
# 인스톨러 빌드

## 준비물

- [Inno Setup 6](https://jrsoftware.org/isdl.php) (한국어 언어 파일 포함 설치)

## 빌드 절차

```powershell
# 1) 애플리케이션 릴리스 빌드
.\publish.ps1

# 2) 인스톨러 컴파일
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\GameTimerPro.iss
```

산출물: `installer\Output\PCTimerSetup-0.10.0.exe`

## 이 인스톨러가 하는 일

| 항목 | 이유 |
|---|---|
| `Program Files`에 설치 | 표준 계정(자녀)이 실행 파일을 지우거나 바꿀 수 없게 한다 |
| `%ProgramData%\GameTimerPro` ACL을 `users-readexec`로 조임 | 자녀가 `settings.dat`를 삭제하는 우회를 막는다 |
| `HKLM\SOFTWARE\GameTimerPro\Provisioned = 1` 기록 | 설정 파일이 사라졌을 때 "첫 실행"이 아니라 "변조"로 판정하게 한다 |
| 계정 분리 안내 표시 | 이 제품의 방어는 계정 분리를 전제로 한다 |

## 코드 서명

Sprint 3의 범위다. 서명하지 않은 인스톨러는 SmartScreen 경고를 띄우며,
저수준 키보드 훅 때문에 일부 백신이 오탐할 수 있다.
```

- [ ] **Step 3: 사용자 설치 가이드 작성**

`docs/사용자-설치-가이드.md`

```markdown
# PC Timer 설치 가이드

## 1. 설치 전에 — 계정을 나눠 주세요

PC Timer 의 잠금은 **부모 계정과 자녀 계정이 분리되어 있을 때** 제대로 동작합니다.
같은 계정을 함께 쓰면 자녀가 프로그램을 종료하거나 설정을 지울 수 있습니다.

### 자녀용 표준 계정 만들기

1. `설정` → `계정` → `가족 및 다른 사용자`
2. `계정 추가` → `이 사람의 로그인 정보가 없습니다` → `Microsoft 계정 없이 사용자 추가`
3. 자녀 이름과 비밀번호 입력
4. 만들어진 계정이 **"표준 사용자"** 인지 확인 (관리자가 아니어야 합니다)

## 2. 설치

1. `PCTimerSetup-0.10.0.exe` 실행
2. Windows 가 "이 앱이 디바이스를 변경할 수 있도록 허용하시겠습니까?" 라고 물으면 **예**
   - 프로그램 설치와 보호 설정에 관리자 권한이 필요합니다
3. SmartScreen 경고가 뜨면 `추가 정보` → `실행`
   - 아직 코드 서명 인증서를 적용하기 전이라 나타나는 경고입니다

## 3. 첫 실행 — 복구 코드를 꼭 적어 두세요

1. **부모 계정으로** PC Timer 실행
2. `설정` → `비밀번호 설정`
3. 비밀번호를 정하면 **복구 코드**가 화면에 표시됩니다

> ⚠️ **복구 코드는 이 화면에서만 볼 수 있습니다.**
> 종이에 적어 자녀가 찾을 수 없는 곳에 보관하세요.
> 비밀번호를 잊으면 이 코드가 유일한 해제 방법입니다.

4. (선택) `긴급 비밀번호 설정` — 평소 비밀번호와 별개로 쓸 해제용 비밀번호

## 4. 사용

1. 자녀 계정으로 로그인
2. PC Timer 실행 → 사용할 시간 입력 → `시작`
3. 시간이 끝나면 모든 모니터가 잠깁니다
4. 부모가 비밀번호를 입력하면 해제됩니다

## 자주 묻는 질문

**Q. 자녀가 작업 관리자로 프로그램을 끄면 어떻게 되나요?**
A. 현재 버전에서는 잠금이 풀립니다. 자녀 계정을 **표준 사용자**로 만들고
부모 계정에서 프로그램을 실행하면 자녀가 종료할 수 없습니다.
프로그램 자체가 종료를 막는 기능은 다음 버전에서 제공될 예정입니다.

**Q. 시스템 시간을 바꾸면 시간이 늘어나나요?**
A. 아닙니다. 남은 시간은 시스템 시계와 무관하게 계산되며,
시간 변경이 감지되면 기록에 남습니다.

**Q. 설정 파일을 지우면 잠금이 풀리나요?**
A. 아닙니다. 설정이 사라지면 프로그램이 변조로 판단하고
복구 코드를 요구합니다.

**Q. 백신이 악성코드로 잡습니다.**
A. 키보드 입력을 차단하는 기능 때문에 일부 백신이 오탐합니다.
백신의 예외 목록에 추가해 주세요. 코드 서명 인증서 적용을 준비 중입니다.

**Q. 비밀번호와 복구 코드를 모두 잃어버렸습니다.**
A. 프로그램을 제거하고 다시 설치해야 합니다.
제거에는 관리자 권한이 필요합니다.
```

- [ ] **Step 4: 인스톨러 빌드 및 검증**

```powershell
.\publish.ps1
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\GameTimerPro.iss
```

기대 결과: `installer\Output\PCTimerSetup-0.10.0.exe` 생성.

- [ ] **Step 5: 수동 검증 (가상 머신 권장)**

| # | 절차 | 기대 결과 |
|---|---|---|
| 1 | 관리자 계정에서 인스톨러 실행 | UAC 프롬프트 → 설치 완료 후 계정 분리 안내 표시 |
| 2 | `regedit`로 `HKLM\SOFTWARE\GameTimerPro` 확인 | `Provisioned = 1` 존재 |
| 3 | `%ProgramData%\GameTimerPro` 우클릭 → 속성 → 보안 | `Users`에 "쓰기" 권한 없음 |
| 4 | **표준 계정으로 로그인** 후 `settings.dat` 삭제 시도 | "권한이 필요합니다" — 삭제 불가 |
| 5 | 표준 계정에서 PC Timer 실행 → 타이머 만료 → 잠금 | 정상 잠금 |
| 6 | 프로그램 제거 | `%ProgramData%\GameTimerPro`와 HKLM 키가 함께 제거됨 |

- [ ] **Step 6: `.gitignore`에 인스톨러 산출물 추가**

```
# Installer output
installer/Output/
publish/
```

- [ ] **Step 7: 커밋**

```powershell
git add installer/ docs/사용자-설치-가이드.md .gitignore
git commit -m "feat: Inno Setup 인스톨러 및 ProgramData ACL 보호 추가"
```

---

## Sprint 1 완료 기준 (Definition of Done)

- [ ] `dotnet test` 전체 통과 (82개 테스트)
- [ ] `dotnet build` 경고 없이 성공
- [ ] 인스톨러가 빌드되고 설치·제거가 정상 동작
- [ ] **표준 계정에서 `%ProgramData%\GameTimerPro\settings.dat`를 삭제할 수 없다**
- [ ] **관리자 권한으로 삭제하더라도, 재실행 시 복구 코드를 요구하고 기본 설정으로 열리지 않는다**
- [ ] **복구 코드로 해제하면 새 비밀번호를 설정할 수 있고 새 복구 코드가 발급된다**
- [ ] 복구 코드 3회 실패 시 5분 대기가 걸린다
- [ ] 구버전 `%AppData%` 설정이 자동 이관된다
- [ ] `events.jsonl`에 잠금·해제·변조·시계조작 이벤트가 기록된다
- [ ] 긴급 비밀번호를 설정하고 잠금 화면에서 사용할 수 있다

## Sprint 1에서 의도적으로 다루지 않는 것

| 남은 우회 경로 | 해결 시점 |
|---|---|
| 작업 관리자로 프로세스 종료 | Sprint 2 — Windows 서비스 분리 |
| 안전 모드 부팅 | Sprint 2 — 서비스 시작 유형 정책 |
| 관리자 권한 게임 위에서 훅 무효 (UIPI) | Sprint 2 — 서비스에서 세션 단위 처리 |
| 부모 원격 관리·리포트 | Sprint 2 — 이메일 리포트, 연장 요청 승인 |
| 트레이 메뉴·통계 화면 | Sprint 2 |
| 코드 서명·백신 화이트리스트 | Sprint 3 |
| 제품 홍보 페이지 | Sprint 4 |
