# GameTimer Pro - 개발 가이드

> 마지막 수정: 2026-12-20 (v2.0 네이티브 전환. 이전 내용 백업: `docs/archive/CLAUDE_2026-12-20_백업.md`)

## 프로젝트 지침 (최우선)

**목적**: 컴퓨터를 오래 하는 **자녀의 PC 사용 시간을 부모가 제한·관리**하는 프로그램.

1. **자녀가 임의로 해제할 수 없어야 한다.** 제어 판단은 SYSTEM 서비스가 하고, 자녀 세션 프로그램(에이전트)은 표시만 한다. 자녀 = 표준 사용자, 부모 = 관리자 계정을 전제로 설계한다. 우회 경로를 새로 만들거나 넓히는 변경(예: 하드코딩된 마스터 키, 자녀 권한으로 쓸 수 있는 설정 파일)은 하지 않는다.
2. **부모가 통제권을 가진다.** 연장·해제·설정·복구는 부모 인증(암호, 복구 코드, Windows 관리자 계정, 모바일 OTP)을 거친다. 암호 오류 5회 시 PC 강제 종료.
3. **효율적인 시간 관리**: 평일/주말 한도, 사용 가능 시간대, 마감 전 알림, 사용 기록, 간편 연장.
4. **작은 용량**: 주력은 `native/`의 **Win32 C++** 단일 실행파일(현재 약 300KB, 런타임 불필요). .NET 런타임 동봉 배포는 하지 않는다. 외부 라이브러리는 꼭 필요한 경우에만, MIT 등 배포에 문제없는 라이선스로.
5. **외부 배포 예정**: 제품명·배포처 표시는 `native/src/branding.h`에서만 정의하고 코드에 기관명을 쓰지 않는다. 코드 서명, 설치 프로그램, 개인정보 고지는 `docs/아키텍처설계_v2.0.md` 7장 체크리스트를 따른다.

## 현재 구조 (v2.0)

- `native/` — **주력 구현 (Win32 C++)**. 빌드·테스트: `native/README.md`
  - `GameTimer.exe /service` SYSTEM 서비스, `/agent` 자녀 세션 잠금 화면·트레이, `/settings` 부모 설정
  - Windows 비의존 핵심 로직(`policy`, `serialize`)은 Linux에서 `make -C native test`로 테스트
  - 암호/OTP와 빌드는 GitHub Actions `.github/workflows/native.yml`(Windows 러너)에서 검증
- `docs/아키텍처설계_v2.0.md` — 아키텍처, 우회 대응, 암호 복구 방안, 모바일 연동 검토, 배포 체크리스트
- `GameTimerPro/` — 기존 WPF(.NET 6) 구현. **참고용(유지보수 중단)**. 아래 C#/WPF 절은 이 구현에 대한 기록이다.

---

# (참고) WPF 구현 가이드 - v1.x

## 프로젝트 개요
PC 사용 시간을 제한하고 관리하는 윈도우 데스크톱 애플리케이션 (v1.x WPF 구현)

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

> ⚠️ v2.0에서 폐기: 코드에 고정된 마스터 키는 실행파일에서 쉽게 추출되어 자녀가 해제할 수 있다. v2.0은 설치마다 무작위로 만드는 복구 코드(해시만 저장)와 Windows 관리자 계정 인증을 쓴다.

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

---

## 작업 관리 워크플로우

### todo.md 자동 업데이트 규칙

프로젝트의 진행 상황을 체계적으로 관리하기 위해 다음 규칙을 따릅니다:

#### 1. 작업 완료 시
```
작업을 완료할 때마다 todo.md 파일을 즉시 업데이트합니다:

1. 완료된 작업을 "진행 중인 작업" 섹션에서 제거
2. "완료된 작업" 섹션에 체크박스와 함께 추가
3. "남은 작업"에서 해당 항목 제거 또는 체크 표시
4. "마지막 업데이트" 날짜 갱신
5. "작업 히스토리" 섹션에 날짜와 함께 주요 완료 내역 기록
```

#### 2. 새 작업 시작 시
```
1. "진행 중인 작업" 섹션에 작업 추가
2. "마지막 업데이트" 날짜 갱신
```

#### 3. 버그/이슈 발견 시
```
1. "알려진 문제" 섹션에 우선순위와 함께 추가
2. 우선순위: 높음/중간/낮음으로 분류
3. 재현 방법 및 임시 해결책이 있다면 함께 기록
```

#### 4. 주간 리뷰
```
매주 금요일:
1. 완료된 작업 요약
2. 다음 주 계획 수립
3. 마일스톤 진행 상황 체크
4. "작업 히스토리"에 주간 요약 추가
```

### 자동화 스크립트 (향후 구현)
```python
# scripts/update_todo.py
# Claude Code가 작업 완료 시 자동으로 todo.md를 업데이트하는 스크립트
# .claude/agents/todo-updater.md 에이전트와 연동
```

---

## 문서화 규칙

### Markdown 파일 네이밍 컨벤션

프로젝트의 모든 문서화 파일은 일관된 네이밍 규칙을 따릅니다:

#### 1. 일반 문서 (타임스탬프 없음)
```
- CLAUDE.md (프로젝트 가이드 - 항상 최신 상태 유지)
- README.md (프로젝트 소개)
- todo.md (작업 진행 현황 - 지속적 업데이트)
- 개발명세서.md (기획 문서)
```

#### 2. 타임스탬프 포함 문서
```
특정 시점의 스냅샷이나 버전별 문서:

형식: [문서명]_YYYY-MM-DD.md
예시:
- 릴리스노트_2025-10-21.md
- 테스트리포트_2025-10-21.md
- 버그리포트_2025-10-21.md
- 회의록_2025-10-21.md
- 성능분석_2025-10-21.md
```

#### 3. 버전별 문서
```
형식: [문서명]_v[버전].md
예시:
- API문서_v1.0.md
- 사용자매뉴얼_v1.0.md
- 아키텍처설계_v2.0.md
```

#### 4. 백업/아카이브 문서
```
주요 문서 수정 전 백업:

형식: archive/[문서명]_YYYY-MM-DD_백업.md
예시:
- archive/CLAUDE_2025-10-14_백업.md
- archive/todo_2025-10-20_백업.md
```

### 문서 생성 시 자동 타임스탬프 규칙

```markdown
# 모든 .md 파일 상단에 메타데이터 포함

예시:
---
작성일: 2025-10-21
마지막 수정: 2025-10-21
작성자: Claude Code
버전: 1.0
---

# 문서 제목
...
```

### 문서 디렉토리 구조
```
timestop/
├── CLAUDE.md                    # 메인 개발 가이드
├── README.md                    # 프로젝트 소개
├── todo.md                      # 작업 현황
├── 개발명세서.md                # 기획 문서
│
├── docs/                        # 문서 디렉토리
│   ├── 사용자매뉴얼_v1.0.md
│   ├── API문서_v1.0.md
│   ├── 아키텍처설계.md
│   │
│   ├── reports/                 # 리포트 (타임스탬프 필수)
│   │   ├── 테스트리포트_2025-10-21.md
│   │   ├── 성능분석_2025-10-21.md
│   │   └── 버그리포트_2025-10-21.md
│   │
│   ├── releases/                # 릴리스 노트
│   │   ├── v1.0.0_2025-11-15.md
│   │   └── v1.1.0_2025-12-01.md
│   │
│   └── archive/                 # 아카이브
│       ├── CLAUDE_2025-10-14_백업.md
│       └── todo_2025-10-20_백업.md
│
└── .claude/
    └── agents/                  # Claude Code 에이전트
```

---

## .claude/agents 활용 가이드

### Agent 시스템 개요

`.claude/agents` 디렉토리는 반복적인 작업을 자동화하고 일관성 있는 코드/문서 생성을 돕는
커스텀 에이전트들을 저장하는 공간입니다.

### 에이전트 디렉토리 구조

```
.claude/
├── agents/
│   ├── code-generator/          # 코드 생성 에이전트
│   │   ├── mvvm-viewmodel.md
│   │   ├── wpf-window.md
│   │   └── service-class.md
│   │
│   ├── documentation/           # 문서화 에이전트
│   │   ├── api-doc.md
│   │   ├── release-notes.md
│   │   └── user-manual.md
│   │
│   ├── testing/                 # 테스트 에이전트
│   │   ├── unit-test.md
│   │   ├── integration-test.md
│   │   └── ui-test.md
│   │
│   ├── refactoring/             # 리팩토링 에이전트
│   │   ├── code-cleanup.md
│   │   ├── performance-optimizer.md
│   │   └── security-check.md
│   │
│   └── project-management/      # 프로젝트 관리 에이전트
│       ├── todo-updater.md
│       ├── changelog-generator.md
│       └── dependency-checker.md
│
└── settings.local.json          # 로컬 설정
```

### 에이전트 사용 방법

#### 1. 코드 생성 에이전트 활용
```
상황: 새로운 WPF Window + ViewModel을 생성해야 할 때

Claude Code에게 요청:
"@.claude/agents/code-generator/wpf-window.md를 사용하여
UsageStatisticsWindow를 생성해줘"

에이전트가 자동으로:
1. XAML 파일 생성 (일관된 스타일 적용)
2. Code-behind 생성
3. ViewModel 생성 (MVVM 패턴 준수)
4. 필요한 using 문 자동 추가
5. CLAUDE.md 체크리스트 업데이트
6. todo.md에 완료 항목 추가
```

#### 2. 문서화 에이전트 활용
```
상황: 릴리스 노트를 작성해야 할 때

Claude Code에게 요청:
"@.claude/agents/documentation/release-notes.md를 사용하여
v1.0.0 릴리스 노트를 생성해줘"

에이전트가 자동으로:
1. Git 커밋 로그 분석
2. todo.md의 완료 항목 참조
3. 알려진 문제 섹션 포함
4. 표준 포맷으로 릴리스 노트 생성
5. docs/releases/ 디렉토리에 타임스탬프와 함께 저장
```

#### 3. 테스트 에이전트 활용
```
상황: 새로운 Service 클래스에 대한 단위 테스트 필요

Claude Code에게 요청:
"@.claude/agents/testing/unit-test.md를 사용하여
TimerManager 클래스의 테스트를 생성해줘"

에이전트가 자동으로:
1. xUnit 테스트 클래스 생성
2. 모든 public 메서드에 대한 테스트 작성
3. Moq를 사용한 의존성 모킹
4. Arrange-Act-Assert 패턴 적용
5. 테스트 커버리지 주석 추가
```

#### 4. 프로젝트 관리 에이전트 활용
```
상황: 주간 작업 완료 후 todo.md 업데이트 필요

Claude Code에게 요청:
"@.claude/agents/project-management/todo-updater.md를 실행하여
이번 주 완료 작업을 정리해줘"

에이전트가 자동으로:
1. Git 커밋 분석
2. 완료된 기능 파악
3. todo.md 업데이트
4. 작업 히스토리에 주간 요약 추가
5. 다음 주 우선순위 제안
```

### 에이전트 작성 가이드

각 에이전트는 Markdown 형식으로 작성되며, 다음 구조를 따릅니다:

```markdown
# 에이전트명

## 목적
이 에이전트가 수행하는 작업에 대한 설명

## 입력 매개변수
- param1: 설명
- param2: 설명

## 실행 단계
1. 첫 번째 단계
2. 두 번째 단계
...

## 출력 형식
생성될 파일/결과물에 대한 설명

## 예시
실제 사용 예시

## 의존성
필요한 도구/라이브러리

## 주의사항
특별히 주의해야 할 사항
```

### 권장 에이전트 활용 시나리오

#### 개발 단계별 에이전트 활용

**1. 설계 단계**
- `@.claude/agents/documentation/architecture-design.md`
- 아키텍처 다이어그램 생성
- 클래스 다이어그램 생성

**2. 구현 단계**
- `@.claude/agents/code-generator/mvvm-viewmodel.md`
- `@.claude/agents/code-generator/service-class.md`
- 일관된 코드 스타일 적용

**3. 테스트 단계**
- `@.claude/agents/testing/unit-test.md`
- `@.claude/agents/testing/integration-test.md`
- 테스트 커버리지 보고서 생성

**4. 리팩토링 단계**
- `@.claude/agents/refactoring/code-cleanup.md`
- `@.claude/agents/refactoring/performance-optimizer.md`
- 코드 품질 향상

**5. 배포 단계**
- `@.claude/agents/documentation/release-notes.md`
- `@.claude/agents/project-management/changelog-generator.md`
- 배포 체크리스트 자동 생성

### 에이전트 개발 우선순위

#### 즉시 구현해야 할 에이전트
1. **todo-updater.md** - todo.md 자동 업데이트
2. **wpf-window.md** - WPF Window 템플릿 생성
3. **unit-test.md** - 단위 테스트 자동 생성

#### 중기적으로 구현할 에이전트
4. **release-notes.md** - 릴리스 노트 생성
5. **code-cleanup.md** - 코드 정리 자동화
6. **dependency-checker.md** - NuGet 패키지 업데이트 체크

#### 장기적으로 구현할 에이전트
7. **performance-profiler.md** - 성능 분석 자동화
8. **security-scanner.md** - 보안 취약점 검사
9. **i18n-generator.md** - 다국어 리소스 생성

---

## Claude Code 작업 시 체크리스트

### 모든 작업 시작 전
```
1. [ ] todo.md에서 현재 우선순위 확인
2. [ ] 관련 에이전트가 있는지 .claude/agents/ 확인
3. [ ] 작업 내용을 "진행 중인 작업"에 추가
```

### 코드 작성 시
```
1. [ ] CLAUDE.md의 코딩 스타일 가이드 준수
2. [ ] 적절한 에이전트 활용 (.claude/agents/)
3. [ ] 주석 및 XML 문서화 주석 작성
4. [ ] 에러 처리 및 로깅 추가
```

### 작업 완료 시
```
1. [ ] 빌드 및 테스트 실행
2. [ ] todo.md 업데이트 (완료 항목 이동)
3. [ ] CLAUDE.md 체크리스트 업데이트 (해당되는 경우)
4. [ ] Git 커밋 (의미 있는 커밋 메시지)
5. [ ] 작업 히스토리에 주요 변경사항 기록
```

### 문서 작성 시
```
1. [ ] 파일명 네이밍 컨벤션 준수
2. [ ] 타임스탬프 필요 여부 확인
3. [ ] 메타데이터 헤더 추가
4. [ ] 적절한 디렉토리에 저장 (docs/ 등)
```

### 주간 리뷰 시
```
1. [ ] todo.md 주간 요약 작성
2. [ ] 완료/미완료 작업 분석
3. [ ] 다음 주 우선순위 설정
4. [ ] 알려진 문제 재검토
5. [ ] 마일스톤 진행 상황 체크
```

---

## 버전 관리 전략

### Git 커밋 메시지 규칙

```
형식: [타입] 간단한 설명

타입:
- feat: 새로운 기능
- fix: 버그 수정
- docs: 문서 수정
- style: 코드 포맷팅
- refactor: 코드 리팩토링
- test: 테스트 추가/수정
- chore: 빌드 작업, 패키지 관리

예시:
[feat] TimerManager에 일시정지 기능 추가
[fix] LockScreen에서 다중 모니터 버그 수정
[docs] todo.md 업데이트 - Phase 1 완료 항목 추가
[refactor] PasswordManager 성능 개선
```

### 브랜치 전략

```
main (master)
├── develop               # 개발 메인 브랜치
│   ├── feature/timer    # 기능별 브랜치
│   ├── feature/lock
│   ├── feature/tray
│   └── bugfix/hook-issue
└── release/v1.0         # 릴리스 브랜치
```

---

## 개발 환경 설정

### 필수 VS Code 확장
```
- C# Dev Kit
- .NET Install Tool
- WPF Designer
- GitLens
- Markdown All in One
- Error Lens
```

### 권장 설정 (.vscode/settings.json)
```json
{
  "editor.formatOnSave": true,
  "csharp.format.enable": true,
  "files.autoSave": "afterDelay",
  "files.autoSaveDelay": 1000
}
```
