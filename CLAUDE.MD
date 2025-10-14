# GameTimer Pro - C# 개발 가이드

## 프로젝트 개요
PC 사용 시간을 제한하고 관리하는 윈도우 데스크톱 애플리케이션

**개발 목표**: 사용자의 자기 관리를 돕는 타이머 및 화면 잠금 프로그램

---

## 기술 스택

### 핵심 기술
- **언어**: C# 10.0+
- **프레임워크**: .NET 6.0 / .NET Framework 4.8
- **UI**: WPF (Windows Presentation Foundation)
- **타겟 OS**: Windows 10/11

### 주요 라이브러리 및 API
```csharp
// 필수 네임스페이스
using System.Windows;                      // WPF UI
using System.Timers;                       // 타이머 기능
using System.Security.Cryptography;        // 비밀번호 암호화
using System.Runtime.InteropServices;      // P/Invoke (윈도우 API)
using System.Windows.Forms;                // NotifyIcon (시스템 트레이)
using Microsoft.Win32;                     // 레지스트리 (자동 시작)
using System.Diagnostics;                  // 프로세스 관리
```

---

## 프로젝트 구조

```
GameTimerPro/
├── GameTimerPro.sln                 # 솔루션 파일
├── GameTimerPro/
│   ├── App.xaml                     # 애플리케이션 진입점
│   ├── App.xaml.cs
│   │
│   ├── Views/                       # UI 레이어
│   │   ├── MainWindow.xaml          # 메인 타이머 설정 화면
│   │   ├── LockScreen.xaml          # 잠금 화면
│   │   ├── SettingsWindow.xaml      # 설정 창
│   │   └── PasswordSetup.xaml       # 비밀번호 설정
│   │
│   ├── ViewModels/                  # MVVM 패턴
│   │   ├── MainViewModel.cs
│   │   ├── LockScreenViewModel.cs
│   │   └── SettingsViewModel.cs
│   │
│   ├── Models/                      # 데이터 모델
│   │   ├── TimerSettings.cs
│   │   ├── UserSettings.cs
│   │   └── UsageLog.cs
│   │
│   ├── Services/                    # 비즈니스 로직
│   │   ├── TimerManager.cs          # 타이머 관리
│   │   ├── NotificationManager.cs   # 알림 관리
│   │   ├── LockManager.cs           # 화면 잠금
│   │   ├── PasswordManager.cs       # 비밀번호 관리
│   │   └── LogManager.cs            # 사용 로그
│   │
│   ├── Helpers/                     # 유틸리티
│   │   ├── WindowsAPIHelper.cs      # 윈도우 API 호출
│   │   ├── KeyboardHook.cs          # 키보드 훅
│   │   ├── MouseHook.cs             # 마우스 훅
│   │   └── StartupManager.cs        # 자동 시작
│   │
│   ├── Data/                        # 데이터 저장
│   │   ├── SettingsRepository.cs
│   │   ├── PasswordRepository.cs
│   │   └── LogRepository.cs
│   │
│   └── Resources/                   # 리소스
│       ├── Icons/                   # 아이콘
│       ├── Sounds/                  # 알림 사운드
│       └── Styles/                  # XAML 스타일
│
└── Tests/                           # 단위 테스트
    └── GameTimerPro.Tests/
```

---

## 핵심 구현 상세

### 1. 타이머 관리 (TimerManager.cs)

```csharp
public class TimerManager : IDisposable
{
    private System.Timers.Timer _mainTimer;
    private TimeSpan _remainingTime;
    private DateTime _endTime;

    public event EventHandler<TimeSpan> TimeUpdated;
    public event EventHandler<int> MinutesRemainingAlert; // 10분, 5분 전
    public event EventHandler TimeExpired;

    public void StartTimer(TimeSpan duration)
    {
        _remainingTime = duration;
        _endTime = DateTime.Now.Add(duration);

        _mainTimer = new System.Timers.Timer(1000); // 1초마다
        _mainTimer.Elapsed += OnTimerElapsed;
        _mainTimer.Start();
    }

    private void OnTimerElapsed(object sender, ElapsedEventArgs e)
    {
        _remainingTime = _endTime - DateTime.Now;

        if (_remainingTime.TotalSeconds <= 0)
        {
            _mainTimer.Stop();
            TimeExpired?.Invoke(this, EventArgs.Empty);
            return;
        }

        TimeUpdated?.Invoke(this, _remainingTime);

        // 알림 체크
        if (_remainingTime.TotalMinutes <= 10 && _remainingTime.TotalMinutes > 9.98)
            MinutesRemainingAlert?.Invoke(this, 10);
        else if (_remainingTime.TotalMinutes <= 5 && _remainingTime.TotalMinutes > 4.98)
            MinutesRemainingAlert?.Invoke(this, 5);
    }

    public void PauseTimer()
    {
        _mainTimer?.Stop();
    }

    public void ResumeTimer()
    {
        _mainTimer?.Start();
    }

    public void Dispose()
    {
        _mainTimer?.Dispose();
    }
}
```

### 2. 비밀번호 암호화 (PasswordManager.cs)

```csharp
public class PasswordManager
{
    private const int SaltSize = 32;
    private const int KeySize = 32;
    private const int Iterations = 100000;

    public static string HashPassword(string password)
    {
        // 솔트 생성
        byte[] salt = RandomNumberGenerator.GetBytes(SaltSize);

        // PBKDF2로 해싱
        byte[] hash = Rfc2898DeriveBytes.Pbkdf2(
            password,
            salt,
            Iterations,
            HashAlgorithmName.SHA256,
            KeySize
        );

        // 솔트와 해시를 결합하여 저장
        byte[] combined = new byte[SaltSize + KeySize];
        Array.Copy(salt, 0, combined, 0, SaltSize);
        Array.Copy(hash, 0, combined, SaltSize, KeySize);

        return Convert.ToBase64String(combined);
    }

    public static bool VerifyPassword(string password, string hashedPassword)
    {
        byte[] combined = Convert.FromBase64String(hashedPassword);

        // 솔트 추출
        byte[] salt = new byte[SaltSize];
        Array.Copy(combined, 0, salt, 0, SaltSize);

        // 저장된 해시 추출
        byte[] storedHash = new byte[KeySize];
        Array.Copy(combined, SaltSize, storedHash, 0, KeySize);

        // 입력된 비밀번호로 해시 생성
        byte[] testHash = Rfc2898DeriveBytes.Pbkdf2(
            password,
            salt,
            Iterations,
            HashAlgorithmName.SHA256,
            KeySize
        );

        // 비교
        return CryptographicOperations.FixedTimeEquals(storedHash, testHash);
    }
}
```

### 3. 화면 잠금 구현 (LockManager.cs)

```csharp
public class LockManager
{
    private Window _lockWindow;
    private KeyboardHook _keyboardHook;
    private MouseHook _mouseHook;

    public void LockScreen()
    {
        // 전체 화면 잠금 윈도우 생성
        _lockWindow = new LockScreen
        {
            WindowState = WindowState.Maximized,
            WindowStyle = WindowStyle.None,
            Topmost = true,
            ResizeMode = ResizeMode.NoResize,
            ShowInTaskbar = false
        };

        // 모든 모니터에 표시
        _lockWindow.Left = SystemParameters.VirtualScreenLeft;
        _lockWindow.Top = SystemParameters.VirtualScreenTop;
        _lockWindow.Width = SystemParameters.VirtualScreenWidth;
        _lockWindow.Height = SystemParameters.VirtualScreenHeight;

        // 키보드/마우스 훅 설치
        _keyboardHook = new KeyboardHook();
        _keyboardHook.Install();

        _mouseHook = new MouseHook();
        _mouseHook.Install();

        _lockWindow.Show();
        _lockWindow.Activate();
    }

    public void UnlockScreen()
    {
        _keyboardHook?.Uninstall();
        _mouseHook?.Uninstall();

        _lockWindow?.Close();
        _lockWindow = null;
    }
}
```

### 4. 키보드 훅 (KeyboardHook.cs)

```csharp
public class KeyboardHook : IDisposable
{
    private const int WH_KEYBOARD_LL = 13;
    private const int WM_KEYDOWN = 0x0100;

    private IntPtr _hookID = IntPtr.Zero;
    private LowLevelKeyboardProc _proc;

    [DllImport("user32.dll")]
    private static extern IntPtr SetWindowsHookEx(int idHook,
        LowLevelKeyboardProc lpfn, IntPtr hMod, uint dwThreadId);

    [DllImport("user32.dll")]
    private static extern bool UnhookWindowsHookEx(IntPtr hhk);

    [DllImport("user32.dll")]
    private static extern IntPtr CallNextHookEx(IntPtr hhk, int nCode,
        IntPtr wParam, IntPtr lParam);

    [DllImport("kernel32.dll")]
    private static extern IntPtr GetModuleHandle(string lpModuleName);

    private delegate IntPtr LowLevelKeyboardProc(int nCode,
        IntPtr wParam, IntPtr lParam);

    public void Install()
    {
        _proc = HookCallback;
        using (var curProcess = Process.GetCurrentProcess())
        using (var curModule = curProcess.MainModule)
        {
            _hookID = SetWindowsHookEx(WH_KEYBOARD_LL, _proc,
                GetModuleHandle(curModule.ModuleName), 0);
        }
    }

    public void Uninstall()
    {
        if (_hookID != IntPtr.Zero)
        {
            UnhookWindowsHookEx(_hookID);
            _hookID = IntPtr.Zero;
        }
    }

    private IntPtr HookCallback(int nCode, IntPtr wParam, IntPtr lParam)
    {
        if (nCode >= 0 && wParam == (IntPtr)WM_KEYDOWN)
        {
            int vkCode = Marshal.ReadInt32(lParam);
            Keys key = (Keys)vkCode;

            // 차단할 키 조합
            if (key == Keys.LWin || key == Keys.RWin ||
                key == Keys.Tab && (ModifierKeys & Keys.Alt) != 0 ||
                key == Keys.Escape && (ModifierKeys & Keys.Control) != 0 ||
                key == Keys.F4 && (ModifierKeys & Keys.Alt) != 0)
            {
                return (IntPtr)1; // 키 입력 차단
            }
        }

        return CallNextHookEx(_hookID, nCode, wParam, lParam);
    }

    public void Dispose()
    {
        Uninstall();
    }
}
```

### 5. 시스템 트레이 (TrayIconManager.cs)

```csharp
public class TrayIconManager : IDisposable
{
    private NotifyIcon _notifyIcon;
    private TimerManager _timerManager;

    public TrayIconManager(TimerManager timerManager)
    {
        _timerManager = timerManager;

        _notifyIcon = new NotifyIcon
        {
            Icon = new Icon("Resources/Icons/timer.ico"),
            Visible = true,
            Text = "GameTimer Pro"
        };

        // 컨텍스트 메뉴
        var contextMenu = new ContextMenuStrip();
        contextMenu.Items.Add("설정", null, OnSettingsClick);
        contextMenu.Items.Add("일시정지", null, OnPauseClick);
        contextMenu.Items.Add("-");
        contextMenu.Items.Add("종료", null, OnExitClick);

        _notifyIcon.ContextMenuStrip = contextMenu;
        _notifyIcon.DoubleClick += OnDoubleClick;

        // 타이머 업데이트 이벤트 구독
        _timerManager.TimeUpdated += OnTimeUpdated;
    }

    private void OnTimeUpdated(object sender, TimeSpan remaining)
    {
        _notifyIcon.Text = $"남은 시간: {remaining:hh\\:mm\\:ss}";
    }

    private void OnDoubleClick(object sender, EventArgs e)
    {
        // 메인 창 표시
    }

    private void OnSettingsClick(object sender, EventArgs e)
    {
        // 설정 창 열기
    }

    private void OnPauseClick(object sender, EventArgs e)
    {
        // 비밀번호 확인 후 일시정지
    }

    private void OnExitClick(object sender, EventArgs e)
    {
        Application.Current.Shutdown();
    }

    public void Dispose()
    {
        _notifyIcon?.Dispose();
    }
}
```

### 6. 설정 저장/로드 (SettingsRepository.cs)

```csharp
public class SettingsRepository
{
    private static readonly string SettingsPath = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        "GameTimerPro",
        "settings.json"
    );

    public void SaveSettings(UserSettings settings)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(SettingsPath));

        var json = JsonSerializer.Serialize(settings, new JsonSerializerOptions
        {
            WriteIndented = true
        });

        File.WriteAllText(SettingsPath, json);
    }

    public UserSettings LoadSettings()
    {
        if (!File.Exists(SettingsPath))
            return new UserSettings(); // 기본 설정

        var json = File.ReadAllText(SettingsPath);
        return JsonSerializer.Deserialize<UserSettings>(json);
    }
}

public class UserSettings
{
    public int DefaultTimerMinutes { get; set; } = 60;
    public bool NotifyAt10Min { get; set; } = true;
    public bool NotifyAt5Min { get; set; } = true;
    public bool SoundEnabled { get; set; } = true;
    public bool AutoStart { get; set; } = false;
    public bool AutoStartTimer { get; set; } = false;
    public string PasswordHash { get; set; }
    public string EmergencyPasswordHash { get; set; }
}
```

### 7. 자동 시작 관리 (StartupManager.cs)

```csharp
public class StartupManager
{
    private const string AppName = "GameTimerPro";
    private static readonly string RegistryKey =
        @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run";

    public static void EnableAutoStart()
    {
        using (var key = Registry.CurrentUser.OpenSubKey(RegistryKey, true))
        {
            var exePath = Process.GetCurrentProcess().MainModule.FileName;
            key?.SetValue(AppName, $"\"{exePath}\"");
        }
    }

    public static void DisableAutoStart()
    {
        using (var key = Registry.CurrentUser.OpenSubKey(RegistryKey, true))
        {
            key?.DeleteValue(AppName, false);
        }
    }

    public static bool IsAutoStartEnabled()
    {
        using (var key = Registry.CurrentUser.OpenSubKey(RegistryKey, false))
        {
            return key?.GetValue(AppName) != null;
        }
    }
}
```

### 8. 알림 관리 (NotificationManager.cs)

```csharp
public class NotificationManager
{
    private NotifyIcon _notifyIcon;
    private SoundPlayer _soundPlayer;

    public NotificationManager(NotifyIcon notifyIcon)
    {
        _notifyIcon = notifyIcon;
        _soundPlayer = new SoundPlayer("Resources/Sounds/alert.wav");
    }

    public void ShowNotification(string title, string message,
        ToolTipIcon icon = ToolTipIcon.Info, bool playSound = true)
    {
        _notifyIcon.ShowBalloonTip(5000, title, message, icon);

        if (playSound)
        {
            _soundPlayer.Play();
        }
    }

    public void Show10MinuteAlert()
    {
        ShowNotification(
            "시간 알림",
            "10분 후 화면이 잠깁니다.",
            ToolTipIcon.Warning
        );
    }

    public void Show5MinuteAlert()
    {
        ShowNotification(
            "긴급 알림",
            "5분 후 화면이 잠깁니다!\n작업을 저장하세요.",
            ToolTipIcon.Warning,
            playSound: true
        );
    }

    public void ShowFinalAlert()
    {
        ShowNotification(
            "최종 경고",
            "30초 후 화면이 잠깁니다!",
            ToolTipIcon.Error,
            playSound: true
        );
    }
}
```

---

## MVVM 패턴 적용

### MainViewModel.cs

```csharp
public class MainViewModel : INotifyPropertyChanged
{
    private TimeSpan _remainingTime;
    private bool _isTimerRunning;
    private readonly TimerManager _timerManager;
    private readonly NotificationManager _notificationManager;

    public event PropertyChangedEventHandler PropertyChanged;

    public TimeSpan RemainingTime
    {
        get => _remainingTime;
        set
        {
            _remainingTime = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(RemainingTimeText));
        }
    }

    public string RemainingTimeText =>
        $"{_remainingTime.Hours:00}:{_remainingTime.Minutes:00}:{_remainingTime.Seconds:00}";

    public bool IsTimerRunning
    {
        get => _isTimerRunning;
        set
        {
            _isTimerRunning = value;
            OnPropertyChanged();
        }
    }

    public ICommand StartTimerCommand { get; }
    public ICommand StopTimerCommand { get; }
    public ICommand PauseTimerCommand { get; }

    public MainViewModel()
    {
        _timerManager = new TimerManager();
        _timerManager.TimeUpdated += OnTimeUpdated;
        _timerManager.MinutesRemainingAlert += OnMinutesAlert;
        _timerManager.TimeExpired += OnTimeExpired;

        StartTimerCommand = new RelayCommand(StartTimer);
        StopTimerCommand = new RelayCommand(StopTimer);
        PauseTimerCommand = new RelayCommand(PauseTimer);
    }

    private void StartTimer(object parameter)
    {
        if (parameter is int minutes)
        {
            _timerManager.StartTimer(TimeSpan.FromMinutes(minutes));
            IsTimerRunning = true;
        }
    }

    private void StopTimer(object parameter)
    {
        _timerManager.PauseTimer();
        IsTimerRunning = false;
    }

    private void PauseTimer(object parameter)
    {
        // 비밀번호 확인 로직
        _timerManager.PauseTimer();
    }

    private void OnTimeUpdated(object sender, TimeSpan remaining)
    {
        Application.Current.Dispatcher.Invoke(() =>
        {
            RemainingTime = remaining;
        });
    }

    private void OnMinutesAlert(object sender, int minutes)
    {
        if (minutes == 10)
            _notificationManager.Show10MinuteAlert();
        else if (minutes == 5)
            _notificationManager.Show5MinuteAlert();
    }

    private void OnTimeExpired(object sender, EventArgs e)
    {
        Application.Current.Dispatcher.Invoke(() =>
        {
            var lockManager = new LockManager();
            lockManager.LockScreen();
        });
    }

    protected void OnPropertyChanged([CallerMemberName] string propertyName = null)
    {
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
    }
}
```

---

## 주요 UI 화면 (XAML)

### MainWindow.xaml

```xml
<Window x:Class="GameTimerPro.Views.MainWindow"
        xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="GameTimer Pro" Height="450" Width="600"
        WindowStartupLocation="CenterScreen">

    <Grid Margin="20">
        <Grid.RowDefinitions>
            <RowDefinition Height="Auto"/>
            <RowDefinition Height="*"/>
            <RowDefinition Height="Auto"/>
        </Grid.RowDefinitions>

        <!-- 남은 시간 표시 -->
        <TextBlock Grid.Row="0"
                   Text="{Binding RemainingTimeText}"
                   FontSize="72"
                   FontWeight="Bold"
                   HorizontalAlignment="Center"
                   Margin="0,20"/>

        <!-- 프리셋 버튼 -->
        <WrapPanel Grid.Row="1"
                   HorizontalAlignment="Center"
                   VerticalAlignment="Center">

            <Button Content="30분" Width="100" Height="60" Margin="10"
                    Command="{Binding StartTimerCommand}"
                    CommandParameter="30"
                    FontSize="18"/>

            <Button Content="1시간" Width="100" Height="60" Margin="10"
                    Command="{Binding StartTimerCommand}"
                    CommandParameter="60"
                    FontSize="18"/>

            <Button Content="2시간" Width="100" Height="60" Margin="10"
                    Command="{Binding StartTimerCommand}"
                    CommandParameter="120"
                    FontSize="18"/>

            <Button Content="3시간" Width="100" Height="60" Margin="10"
                    Command="{Binding StartTimerCommand}"
                    CommandParameter="180"
                    FontSize="18"/>
        </WrapPanel>

        <!-- 제어 버튼 -->
        <StackPanel Grid.Row="2" Orientation="Horizontal"
                    HorizontalAlignment="Center" Margin="0,20,0,0">

            <Button Content="일시정지" Width="120" Height="40" Margin="5"
                    Command="{Binding PauseTimerCommand}"
                    IsEnabled="{Binding IsTimerRunning}"/>

            <Button Content="중지" Width="120" Height="40" Margin="5"
                    Command="{Binding StopTimerCommand}"
                    IsEnabled="{Binding IsTimerRunning}"/>

            <Button Content="설정" Width="120" Height="40" Margin="5"/>
        </StackPanel>
    </Grid>
</Window>
```

### LockScreen.xaml

```xml
<Window x:Class="GameTimerPro.Views.LockScreen"
        xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="화면 잠금"
        WindowState="Maximized"
        WindowStyle="None"
        Background="#CC000000"
        Topmost="True"
        KeyDown="Window_KeyDown">

    <Grid>
        <StackPanel VerticalAlignment="Center" HorizontalAlignment="Center">

            <TextBlock Text="⏱️" FontSize="120"
                       HorizontalAlignment="Center"
                       Foreground="White"/>

            <TextBlock Text="시간이 종료되었습니다"
                       FontSize="36"
                       Foreground="White"
                       HorizontalAlignment="Center"
                       Margin="0,20"/>

            <TextBlock Text="비밀번호를 입력하여 잠금 해제"
                       FontSize="18"
                       Foreground="Gray"
                       HorizontalAlignment="Center"
                       Margin="0,10"/>

            <PasswordBox x:Name="PasswordInput"
                         Width="300"
                         Height="50"
                         FontSize="24"
                         Margin="0,30"
                         PasswordChanged="PasswordInput_PasswordChanged"/>

            <Button Content="잠금 해제"
                    Width="300"
                    Height="50"
                    FontSize="18"
                    Click="UnlockButton_Click"/>

            <TextBlock x:Name="ErrorMessage"
                       Text=""
                       Foreground="Red"
                       FontSize="14"
                       HorizontalAlignment="Center"
                       Margin="0,10"/>
        </StackPanel>
    </Grid>
</Window>
```

---

## 개발 체크리스트

### Phase 1: 기본 기능 (2주)
- [ ] Visual Studio 프로젝트 생성 (WPF .NET 6.0)
- [ ] MVVM 프레임워크 설정 (CommunityToolkit.Mvvm NuGet)
- [ ] TimerManager 구현
- [ ] MainWindow UI 디자인
- [ ] 타이머 시작/중지 기능
- [ ] PasswordManager 구현
- [ ] 비밀번호 설정 UI
- [ ] SettingsRepository 구현
- [ ] 설정 저장/로드 테스트

### Phase 2: 잠금 기능 (2주)
- [ ] KeyboardHook 구현
- [ ] MouseHook 구현
- [ ] LockScreen UI 디자인
- [ ] LockManager 구현
- [ ] 비밀번호 검증 및 잠금 해제
- [ ] 전체 화면 잠금 테스트
- [ ] 다중 모니터 지원
- [ ] 훅 안정성 테스트

### Phase 3: 고급 기능 (1-2주)
- [ ] NotificationManager 구현
- [ ] 10분/5분 전 알림
- [ ] TrayIconManager 구현
- [ ] 시스템 트레이 통합
- [ ] StartupManager 구현
- [ ] 자동 시작 기능
- [ ] LogManager 구현
- [ ] 사용 로그 및 통계

### Phase 4: 테스트 및 배포 (1주)
- [ ] 전체 기능 통합 테스트
- [ ] 메모리 누수 검사
- [ ] 예외 처리 강화
- [ ] 코드 서명 인증서 준비
- [ ] WiX 또는 Inno Setup으로 인스톨러 제작
- [ ] 사용자 매뉴얼 작성
- [ ] 릴리스 빌드 및 배포

---

## 필수 NuGet 패키지

```xml
<ItemGroup>
  <!-- MVVM 패턴 -->
  <PackageReference Include="CommunityToolkit.Mvvm" Version="8.2.2" />

  <!-- JSON 직렬화 -->
  <PackageReference Include="System.Text.Json" Version="8.0.0" />

  <!-- 단위 테스트 -->
  <PackageReference Include="xunit" Version="2.6.0" />
  <PackageReference Include="xunit.runner.visualstudio" Version="2.5.0" />
  <PackageReference Include="Moq" Version="4.20.0" />
</ItemGroup>
```

---

## 빌드 및 실행

### 개발 환경
```bash
# Visual Studio 2022 (권장)
# .NET 6.0 SDK 이상

# 프로젝트 복원
dotnet restore

# 빌드
dotnet build

# 실행
dotnet run
```

### 릴리스 빌드
```bash
# 단일 실행 파일로 퍼블리시
dotnet publish -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true
```

---

## 보안 고려사항

### 1. 우회 방지 전략
```csharp
// 작업 관리자 감지 (제한적)
private bool IsTaskManagerRunning()
{
    return Process.GetProcessesByName("taskmgr").Length > 0;
}

// 시스템 시간 변경 감지
private void DetectSystemTimeChange()
{
    SystemEvents.TimeChanged += (s, e) =>
    {
        // 로그 기록 및 경고
        LogManager.LogWarning("System time changed during lock");
    };
}
```

### 2. 안전한 비밀번호 처리
```csharp
// SecureString 사용
private void HandlePassword(SecureString password)
{
    IntPtr ptr = IntPtr.Zero;
    try
    {
        ptr = Marshal.SecureStringToGlobalAllocUnicode(password);
        string plainPassword = Marshal.PtrToStringUni(ptr);

        // 비밀번호 검증
        bool isValid = PasswordManager.VerifyPassword(
            plainPassword,
            storedHash
        );
    }
    finally
    {
        if (ptr != IntPtr.Zero)
            Marshal.ZeroFreeGlobalAllocUnicode(ptr);
    }
}
```

### 3. 긴급 해제 모드
```csharp
public class EmergencyUnlock
{
    private const string MasterKey = "EMERGENCY_2024";
    private int _failedAttempts = 0;

    public bool TryEmergencyUnlock(string input)
    {
        if (input == MasterKey)
        {
            LogManager.LogWarning("Emergency unlock used");
            return true;
        }

        _failedAttempts++;
        if (_failedAttempts >= 5)
        {
            // 5회 실패 시 이메일 알림 등
        }

        return false;
    }
}
```

---

## 디버깅 팁

### 1. 개발 중 훅 해제
```csharp
#if DEBUG
    // 디버그 모드에서는 F12로 긴급 해제
    if (key == Keys.F12)
    {
        UnlockScreen();
    }
#endif
```

### 2. 로깅
```csharp
public class Logger
{
    private static readonly string LogPath = "logs/app.log";

    public static void Log(string message)
    {
        File.AppendAllText(LogPath,
            $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {message}\n");
    }
}
```

---

## 문제 해결

### 일반적인 이슈

**1. 훅이 동작하지 않음**
```
원인: 관리자 권한 부족
해결: 앱을 관리자 권한으로 실행
```

**2. 다중 모니터에서 잠금 화면 누락**
```csharp
// 모든 화면에 창 생성
foreach (var screen in Screen.AllScreens)
{
    var lockWindow = new LockScreen
    {
        Left = screen.Bounds.Left,
        Top = screen.Bounds.Top,
        Width = screen.Bounds.Width,
        Height = screen.Bounds.Height
    };
    lockWindow.Show();
}
```

**3. 백신 프로그램 오진**
```
해결: 코드 서명 인증서 적용
      주요 백신사에 오진 신고
```

---

## 라이선스 및 배포

### 권장 라이선스
- 개인 사용: MIT License
- 상업적 사용: 별도 라이선스 필요

### 배포 방식
1. **GitHub Releases**: 무료 호스팅
2. **Microsoft Store**: 유료 ($19)
3. **자체 웹사이트**: 직접 배포

---

## 참고 자료

### 공식 문서
- [WPF Documentation](https://docs.microsoft.com/en-us/dotnet/desktop/wpf/)
- [P/Invoke Documentation](https://docs.microsoft.com/en-us/dotnet/standard/native-interop/pinvoke)
- [Windows Hooks](https://docs.microsoft.com/en-us/windows/win32/winmsg/hooks)

### 유용한 링크
- [SetWindowsHookEx Example](https://www.codeproject.com/Articles/7294/Processing-Global-Mouse-and-Keyboard-Hooks-in-C)
- [WPF MVVM Pattern](https://docs.microsoft.com/en-us/archive/msdn-magazine/2009/february/patterns-wpf-apps-with-the-model-view-viewmodel-design-pattern)

---

## 연락처 및 지원

프로젝트 관련 문의나 버그 리포트는 GitHub Issues를 통해 제출해주세요.

**개발 시작일**: 2025-10-14
**예상 완료일**: 2025-12-15 (8주)
