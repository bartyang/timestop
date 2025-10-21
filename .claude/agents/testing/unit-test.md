# Unit Test Generator Agent

## 목적
C# 클래스에 대한 포괄적인 xUnit 단위 테스트를 자동으로 생성합니다.

## 입력 매개변수
- `target_class`: 테스트할 클래스 경로 (예: "GameTimerPro/Services/TimerManager.cs")
- `test_framework`: 테스트 프레임워크 (xunit/nunit/mstest, 기본값: xunit)
- `use_moq`: Moq 사용 여부 (기본값: true)
- `coverage_level`: 테스트 커버리지 수준 (basic/standard/comprehensive, 기본값: standard)

## 실행 단계

### 1. 대상 클래스 분석
```
1. 클래스 파일 읽기
2. 네임스페이스 추출
3. Public 메서드 목록 추출
4. 생성자 파라미터 분석
5. 의존성 (Dependencies) 파악
6. 프로퍼티 및 이벤트 확인
```

### 2. 테스트 클래스 구조 생성
```csharp
using Xunit;
using Moq;
using GameTimerPro.Services;
using System;

namespace GameTimerPro.Tests.Services
{
    /// <summary>
    /// {ClassName}에 대한 단위 테스트
    /// </summary>
    public class {ClassName}Tests
    {
        // Arrange: 테스트 픽스처
        private readonly {ClassName} _sut; // System Under Test
        private readonly Mock<IDependency> _mockDependency;

        public {ClassName}Tests()
        {
            // 테스트 설정
            _mockDependency = new Mock<IDependency>();
            _sut = new {ClassName}(_mockDependency.Object);
        }

        // 테스트 메서드들...
    }
}
```

### 3. 각 메서드에 대한 테스트 생성
```
각 public 메서드에 대해:
1. 정상 시나리오 테스트
2. 경계값 테스트
3. 예외 상황 테스트
4. Null 입력 테스트
```

### 4. Arrange-Act-Assert 패턴 적용
```csharp
[Fact]
public void MethodName_Scenario_ExpectedBehavior()
{
    // Arrange: 테스트 데이터 및 환경 설정
    var input = "test";
    var expected = "result";

    // Act: 테스트 대상 메서드 실행
    var actual = _sut.MethodName(input);

    // Assert: 결과 검증
    Assert.Equal(expected, actual);
}
```

### 5. 테스트 파일 저장
```
경로: Tests/GameTimerPro.Tests/{Namespace}/{ClassName}Tests.cs
```

## 출력 형식

### 생성되는 테스트 파일 예시 (TimerManager)
```csharp
using Xunit;
using Moq;
using GameTimerPro.Services;
using System;
using System.Timers;

namespace GameTimerPro.Tests.Services
{
    /// <summary>
    /// TimerManager에 대한 단위 테스트
    /// 커버리지: 모든 public 메서드 및 이벤트
    /// </summary>
    public class TimerManagerTests : IDisposable
    {
        private readonly TimerManager _sut;

        public TimerManagerTests()
        {
            _sut = new TimerManager();
        }

        #region Constructor Tests

        [Fact]
        public void Constructor_InitializesSuccessfully()
        {
            // Arrange & Act
            var manager = new TimerManager();

            // Assert
            Assert.NotNull(manager);
        }

        #endregion

        #region StartTimer Tests

        [Fact]
        public void StartTimer_WithValidDuration_StartsTimer()
        {
            // Arrange
            var duration = TimeSpan.FromMinutes(5);
            var eventRaised = false;
            _sut.TimeUpdated += (s, e) => eventRaised = true;

            // Act
            _sut.StartTimer(duration);
            System.Threading.Thread.Sleep(1100); // 1초 대기

            // Assert
            Assert.True(eventRaised, "TimeUpdated 이벤트가 발생해야 함");
        }

        [Fact]
        public void StartTimer_WithZeroDuration_ThrowsException()
        {
            // Arrange
            var duration = TimeSpan.Zero;

            // Act & Assert
            Assert.Throws<ArgumentException>(() => _sut.StartTimer(duration));
        }

        [Fact]
        public void StartTimer_WithNegativeDuration_ThrowsException()
        {
            // Arrange
            var duration = TimeSpan.FromMinutes(-5);

            // Act & Assert
            Assert.Throws<ArgumentException>(() => _sut.StartTimer(duration));
        }

        #endregion

        #region PauseTimer Tests

        [Fact]
        public void PauseTimer_WhenRunning_PausesSuccessfully()
        {
            // Arrange
            _sut.StartTimer(TimeSpan.FromMinutes(5));

            // Act
            _sut.PauseTimer();

            // Assert
            // 타이머가 일시정지되었는지 확인하는 로직
        }

        [Fact]
        public void PauseTimer_WhenNotRunning_DoesNotThrow()
        {
            // Act
            var exception = Record.Exception(() => _sut.PauseTimer());

            // Assert
            Assert.Null(exception);
        }

        #endregion

        #region TimeExpired Event Tests

        [Fact]
        public void TimeExpired_WhenTimerEnds_EventIsRaised()
        {
            // Arrange
            var eventRaised = false;
            _sut.TimeExpired += (s, e) => eventRaised = true;

            // Act
            _sut.StartTimer(TimeSpan.FromSeconds(1));
            System.Threading.Thread.Sleep(1200);

            // Assert
            Assert.True(eventRaised, "TimeExpired 이벤트가 발생해야 함");
        }

        #endregion

        #region MinutesRemainingAlert Tests

        [Theory]
        [InlineData(10)]
        [InlineData(5)]
        public void MinutesRemainingAlert_AtSpecificTime_EventIsRaised(int minutes)
        {
            // Arrange
            var alertMinutes = 0;
            _sut.MinutesRemainingAlert += (s, m) => alertMinutes = m;

            // Act
            _sut.StartTimer(TimeSpan.FromMinutes(minutes + 0.1));
            System.Threading.Thread.Sleep(7000); // 충분한 대기

            // Assert
            Assert.Equal(minutes, alertMinutes);
        }

        #endregion

        #region Dispose Tests

        [Fact]
        public void Dispose_ReleasesResources()
        {
            // Arrange
            _sut.StartTimer(TimeSpan.FromMinutes(5));

            // Act
            _sut.Dispose();

            // Assert
            // 타이머가 정리되었는지 확인
            var exception = Record.Exception(() => _sut.Dispose());
            Assert.Null(exception);
        }

        #endregion

        public void Dispose()
        {
            _sut?.Dispose();
        }
    }
}
```

## 사용 예시

### 예시 1: 기본 테스트 생성
```
사용자: "@.claude/agents/testing/unit-test.md를 사용하여
TimerManager 클래스의 테스트를 생성해줘"

에이전트 실행:
1. GameTimerPro/Services/TimerManager.cs 분석
2. 5개 public 메서드 발견
3. 3개 이벤트 발견
4. 각 메서드별 3-5개 테스트 케이스 생성
5. 총 20개 테스트 메서드 생성
6. Tests/GameTimerPro.Tests/Services/TimerManagerTests.cs 저장
```

### 예시 2: Moq를 사용한 복잡한 클래스 테스트
```
사용자: "LockManager 테스트를 만들되, KeyboardHook과 MouseHook을
Moq로 모킹해줘"

에이전트 실행:
1. LockManager의 의존성 분석
2. KeyboardHook, MouseHook Mock 객체 생성
3. DI를 통한 테스트 픽스처 구성
4. 각 메서드의 동작 검증 테스트 생성
5. Mock 객체의 메서드 호출 검증 추가
```

### 예시 3: Theory를 사용한 데이터 기반 테스트
```
사용자: "PasswordManager.HashPassword를 다양한 입력으로 테스트해줘"

에이전트 실행:
[Theory]
[InlineData("password123")]
[InlineData("P@ssw0rd!")]
[InlineData("가나다라마바사")]
[InlineData("12345678")]
public void HashPassword_WithVariousInputs_ReturnsValidHash(string password)
{
    // Arrange & Act
    var hash = PasswordManager.HashPassword(password);

    // Assert
    Assert.NotNull(hash);
    Assert.NotEmpty(hash);
    Assert.NotEqual(password, hash);
}
```

## 커버리지 레벨

### Basic (기본)
```
- Public 메서드의 정상 시나리오만 테스트
- 생성자 테스트
- 간단한 Assert 문
```

### Standard (표준) - 기본값
```
✓ 정상 시나리오
✓ 경계값 테스트
✓ Null 입력 테스트
✓ 예외 상황 테스트
✓ 이벤트 테스트
```

### Comprehensive (포괄적)
```
✓ Standard 레벨의 모든 테스트
✓ Thread-safety 테스트
✓ 성능 테스트
✓ 메모리 누수 테스트
✓ Integration 테스트 스켈레톤
✓ 모든 private 메서드 (Reflection 사용)
```

## 테스트 네이밍 규칙

### 메서드명 패턴
```
{MethodName}_{Scenario}_{ExpectedBehavior}

예시:
- StartTimer_WithValidDuration_StartsTimer
- HashPassword_WithNullInput_ThrowsArgumentNullException
- LockScreen_WhenAlreadyLocked_DoesNotThrow
```

### 카테고리 구분
```csharp
[Trait("Category", "Unit")]
[Trait("Priority", "High")]
public void CriticalMethod_Test() { }
```

## 의존성
- xUnit 2.6.0+
- Moq 4.20.0+
- FluentAssertions (선택적)
- Coverlet (코드 커버리지 측정)

## 자동 생성되는 요소

### 1. Test Fixture
```csharp
- 테스트 클래스 생성자
- IDisposable 구현 (필요시)
- 공통 Mock 객체
- 테스트 데이터 헬퍼
```

### 2. Assertion Helpers
```csharp
// 커스텀 Assert 헬퍼 메서드
private void AssertTimerIsRunning(TimerManager timer)
{
    Assert.NotNull(timer);
    // 추가 검증 로직
}
```

### 3. 테스트 데이터 빌더
```csharp
private UserSettings CreateTestSettings()
{
    return new UserSettings
    {
        DefaultTimerMinutes = 60,
        NotifyAt10Min = true,
        // ...
    };
}
```

## 주의사항

### 중요
1. **비동기 메서드 테스트**: async/await 패턴 올바르게 사용
```csharp
[Fact]
public async Task AsyncMethod_Test()
{
    // Arrange
    // Act
    await _sut.AsyncMethod();
    // Assert
}
```

2. **타이머/Thread 테스트**: 적절한 대기 시간 설정
```csharp
// Thread.Sleep 대신 Task.Delay 사용 권장
await Task.Delay(1000);
```

3. **UI 컴포넌트 테스트**: Dispatcher 사용
```csharp
Application.Current.Dispatcher.Invoke(() =>
{
    // UI 테스트 로직
});
```

### 제외할 항목
```
× Private 메서드 (Standard 레벨까지는)
× UI 이벤트 핸들러 (별도 UI 테스트로)
× 외부 API 호출 (Integration 테스트로)
```

## 코드 커버리지 목표

### 목표 수치
```
- Line Coverage: 80% 이상
- Branch Coverage: 70% 이상
- Method Coverage: 90% 이상
```

### 커버리지 측정
```bash
# Coverlet 사용
dotnet test /p:CollectCoverage=true /p:CoverletOutputFormat=opencover

# 리포트 생성
reportgenerator -reports:coverage.opencover.xml -targetdir:coveragereport
```

## 향후 개선사항
1. AI 기반 엣지 케이스 자동 발견
2. Mutation Testing 통합
3. 성능 벤치마크 자동 생성
4. 시각적 회귀 테스트 (UI)
5. Snapshot Testing 지원
