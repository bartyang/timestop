using System;
using System.Windows.Input;
using System.Windows.Forms;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using GameTimerPro.Services;
using GameTimerPro.Data;
using GameTimerPro.Models;
using GameTimerPro.Helpers;

namespace GameTimerPro.ViewModels;

public partial class MainViewModel : ObservableObject
{
    private readonly TimerManager _timerManager;
    private readonly NotificationManager? _notificationManager;
    private readonly SettingsRepository _settingsRepository;
    private readonly LockManager _lockManager;
    private NotifyIcon? _notifyIcon;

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

    public MainViewModel()
    {
        _timerManager = new TimerManager();
        _settingsRepository = new SettingsRepository();
        _lockManager = new LockManager();
        Settings = _settingsRepository.LoadSettings();

        // 이벤트 구독
        _timerManager.TimeUpdated += OnTimeUpdated;
        _timerManager.MinutesRemainingAlert += OnMinutesAlert;
        _timerManager.FinalAlert += OnFinalAlert;
        _timerManager.TimeExpired += OnTimeExpired;
        _lockManager.Unlocked += OnScreenUnlocked;

        SelectedMinutes = Settings.LastUsedTimerMinutes;
        // 초기 남은 시간은 00:00:00으로 표시
        RemainingTime = TimeSpan.Zero;
    }

    public MainViewModel(NotificationManager notificationManager) : this()
    {
        _notificationManager = notificationManager;
    }

    [RelayCommand]
    private void StartTimer()
    {
        if (string.IsNullOrEmpty(Settings.PasswordHash))
        {
            System.Windows.MessageBox.Show(
                "먼저 비밀번호를 설정해주세요.",
                "비밀번호 필요",
                System.Windows.MessageBoxButton.OK,
                System.Windows.MessageBoxImage.Warning
            );
            return;
        }

        var duration = TimeSpan.FromMinutes(SelectedMinutes);
        _timerManager.StartTimer(duration);
        IsTimerRunning = true;
        IsTimerPaused = false;

        Settings.LastUsedTimerMinutes = SelectedMinutes;
        _settingsRepository.SaveSettings(Settings);

        _notificationManager?.ShowTimerStarted(duration);
    }

    [RelayCommand(CanExecute = nameof(CanPauseTimer))]
    private void PauseTimer()
    {
        // 비밀번호 확인
        var passwordDialog = new Views.PasswordDialog();
        if (passwordDialog.ShowDialog() == true)
        {
            if (PasswordManager.VerifyPassword(passwordDialog.Password, Settings.PasswordHash!))
            {
                _timerManager.PauseTimer();
                IsTimerPaused = true;
                _notificationManager?.ShowTimerPaused();
            }
            else
            {
                System.Windows.MessageBox.Show(
                    "비밀번호가 올바르지 않습니다.",
                    "오류",
                    System.Windows.MessageBoxButton.OK,
                    System.Windows.MessageBoxImage.Error
                );
            }
        }
    }

    private bool CanPauseTimer() => IsTimerRunning && !IsTimerPaused;

    [RelayCommand(CanExecute = nameof(CanResumeTimer))]
    private void ResumeTimer()
    {
        _timerManager.ResumeTimer();
        IsTimerPaused = false;
        _notificationManager?.ShowTimerResumed();
    }

    private bool CanResumeTimer() => IsTimerRunning && IsTimerPaused;

    [RelayCommand(CanExecute = nameof(CanStopTimer))]
    private void StopTimer()
    {
        // 비밀번호 확인
        var passwordDialog = new Views.PasswordDialog();
        if (passwordDialog.ShowDialog() == true)
        {
            if (PasswordManager.VerifyPassword(passwordDialog.Password, Settings.PasswordHash!))
            {
                _timerManager.StopTimer();
                IsTimerRunning = false;
                IsTimerPaused = false;
                RemainingTime = TimeSpan.Zero;
                _notificationManager?.ShowTimerStopped();
            }
            else
            {
                System.Windows.MessageBox.Show(
                    "비밀번호가 올바르지 않습니다.",
                    "오류",
                    System.Windows.MessageBoxButton.OK,
                    System.Windows.MessageBoxImage.Error
                );
            }
        }
    }

    private bool CanStopTimer() => IsTimerRunning;

    [RelayCommand]
    private void SetTimer(string minutes)
    {
        if (int.TryParse(minutes, out int value))
        {
            SelectedMinutes = value;
            // 선택된 시간을 남은 시간 표시에 반영 (타이머 실행 중이 아닐 때만)
            if (!IsTimerRunning)
            {
                RemainingTime = TimeSpan.FromMinutes(value);
                OnPropertyChanged(nameof(RemainingTimeText));
            }
        }
    }

    // int 매개변수를 받는 오버로드 (MainWindow에서 호출용)
    public void SetTimer(int minutes)
    {
        if (string.IsNullOrEmpty(Settings.PasswordHash))
        {
            System.Windows.MessageBox.Show(
                "먼저 비밀번호를 설정해주세요.",
                "비밀번호 필요",
                System.Windows.MessageBoxButton.OK,
                System.Windows.MessageBoxImage.Warning
            );
            return;
        }

        SelectedMinutes = minutes;
        var duration = TimeSpan.FromMinutes(minutes);

        // 사용자 정의 알림이 활성화되어 있으면 해당 시간 전달
        int customAlertMinutes = Settings.NotifyAtCustom ? Settings.CustomNotifyMinutes : 0;
        _timerManager.StartTimer(duration, customAlertMinutes);

        IsTimerRunning = true;
        IsTimerPaused = false;

        Settings.LastUsedTimerMinutes = minutes;
        _settingsRepository.SaveSettings(Settings);

        _notificationManager?.ShowTimerStarted(duration);
    }

    // StopTimer를 외부에서 호출 가능하도록 래퍼 추가
    public void StopTimerFromExternal()
    {
        _timerManager.StopTimer();
        IsTimerRunning = false;
        IsTimerPaused = false;
        RemainingTime = TimeSpan.Zero;
        OnPropertyChanged(nameof(RemainingTimeText));

        // 아이콘을 기본 상태로 복원
        ResetIcon();
    }

    /// <summary>
    /// 아이콘을 기본 상태로 복원
    /// </summary>
    private void ResetIcon()
    {
        try
        {
            var defaultIcon = IconHelper.CreateDefaultIcon();

            if (_notifyIcon != null)
            {
                _notifyIcon.Icon = defaultIcon;
                _notifyIcon.Text = "PC Timer Ver.0.8";
            }

            if (System.Windows.Application.Current.MainWindow != null)
            {
                var bitmapSource = IconHelper.ConvertIconToBitmapSource(defaultIcon);
                System.Windows.Application.Current.MainWindow.Icon = bitmapSource;

                // Title도 기본 상태로 복원
                System.Windows.Application.Current.MainWindow.Title =
                    "PC Timer Ver.0.8 - PC 사용 시간 관리";
            }
        }
        catch
        {
            // 아이콘 복원 실패는 무시
        }
    }

    // PauseTimer를 외부에서 호출 가능하도록 래퍼 추가
    public void PauseTimerFromExternal()
    {
        _timerManager.PauseTimer();
        IsTimerPaused = true;
        _notificationManager?.ShowTimerPaused();
    }

    // ResumeTimer를 외부에서 호출 가능하도록 래퍼 추가
    public void ResumeTimerFromExternal()
    {
        _timerManager.ResumeTimer();
        IsTimerPaused = false;
        _notificationManager?.ShowTimerResumed();
    }

    [RelayCommand]
    private void OpenSettings()
    {
        var settingsWindow = new Views.SettingsWindow();
        if (settingsWindow.ShowDialog() == true)
        {
            // 설정 다시 로드
            Settings = _settingsRepository.LoadSettings();
        }
    }

    private void OnTimeUpdated(object? sender, TimeSpan remaining)
    {
        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            RemainingTime = remaining;
            OnPropertyChanged(nameof(RemainingTimeText));

            // 아이콘 업데이트 (트레이 아이콘과 작업 표시줄 아이콘)
            UpdateIcon(remaining);
        });
    }

    /// <summary>
    /// NotifyIcon 참조 설정 (App.xaml.cs에서 호출)
    /// </summary>
    public void SetNotifyIcon(NotifyIcon notifyIcon)
    {
        _notifyIcon = notifyIcon;
    }

    /// <summary>
    /// 남은 시간에 따라 아이콘 업데이트
    /// </summary>
    private void UpdateIcon(TimeSpan remaining)
    {
        try
        {
            // 동적 아이콘 생성
            var icon = IconHelper.CreateTimeIcon(remaining, IsTimerRunning);

            // NotifyIcon 업데이트 (시스템 트레이)
            if (_notifyIcon != null)
            {
                _notifyIcon.Icon = icon;
                _notifyIcon.Text = $"PC Timer - 남은 시간: {remaining:hh\\:mm\\:ss}";
            }

            // MainWindow 아이콘 및 타이틀 업데이트 (작업 표시줄)
            if (System.Windows.Application.Current.MainWindow != null)
            {
                var bitmapSource = IconHelper.ConvertIconToBitmapSource(icon);
                System.Windows.Application.Current.MainWindow.Icon = bitmapSource;

                // 작업 표시줄 마우스 오버 시 시간 표시를 위해 Title 업데이트
                System.Windows.Application.Current.MainWindow.Title =
                    $"PC Timer - 남은 시간: {remaining:hh\\:mm\\:ss}";
            }
        }
        catch
        {
            // 아이콘 업데이트 실패는 무시
        }
    }

    private void OnMinutesAlert(object? sender, int minutes)
    {
        if (!Settings.NotifyAt10Min && minutes == 10)
            return;

        if (!Settings.NotifyAtCustom && minutes == Settings.CustomNotifyMinutes)
            return;

        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            if (minutes == 10)
                _notificationManager?.Show10MinuteAlert();
            else if (minutes == Settings.CustomNotifyMinutes)
                _notificationManager?.ShowCustomAlert(minutes);
        });
    }

    private void OnFinalAlert(object? sender, EventArgs e)
    {
        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            _notificationManager?.ShowFinalAlert();
        });
    }

    private void OnTimeExpired(object? sender, EventArgs e)
    {
        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            IsTimerRunning = false;
            IsTimerPaused = false;

            // 비밀번호와 사용자 설정 메시지로 잠금 화면 표시
            _lockManager.LockScreen(Settings.PasswordHash, Settings.LockScreenMessage);
            _notificationManager?.ShowScreenLocked();
        });
    }

    partial void OnIsTimerRunningChanged(bool value)
    {
        // CommandManager를 통해 CanExecute 재평가
        CommandManager.InvalidateRequerySuggested();
    }

    partial void OnIsTimerPausedChanged(bool value)
    {
        // CommandManager를 통해 CanExecute 재평가
        CommandManager.InvalidateRequerySuggested();
    }

    private void OnScreenUnlocked(object? sender, EventArgs e)
    {
        // 잠금 해제 시 MainWindow에 알림
        ScreenUnlocked?.Invoke(this, EventArgs.Empty);
    }
}
