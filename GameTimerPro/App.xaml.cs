using System.Configuration;
using System.Data;
using System.Windows;
using System.Windows.Forms;
using GameTimerPro.Data;
using GameTimerPro.Models;
using GameTimerPro.Services;
using GameTimerPro.ViewModels;

namespace GameTimerPro;

/// <summary>
/// Interaction logic for App.xaml
/// </summary>
public partial class App : System.Windows.Application
{
    private NotifyIcon? _notifyIcon;

    protected override void OnStartup(System.Windows.StartupEventArgs e)
    {
        base.OnStartup(e);

        // 설정 로드
        var settingsRepository = new SettingsRepository();
        var settings = settingsRepository.LoadSettings();

        // NotifyIcon 생성 (시스템 트레이 아이콘)
        _notifyIcon = new NotifyIcon
        {
            Visible = true,
            Text = "PC Timer Ver.0.8"
        };

        // 아이콘 파일 로드 (실패해도 계속 진행)
        try
        {
            var iconPath = System.IO.Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "..", "icon.ico");
            if (System.IO.File.Exists(iconPath))
            {
                _notifyIcon.Icon = new System.Drawing.Icon(iconPath);
            }
            else
            {
                // 기본 시스템 아이콘 사용
                _notifyIcon.Icon = System.Drawing.SystemIcons.Application;
            }
        }
        catch
        {
            // 아이콘 로드 실패 시 기본 아이콘 사용
            _notifyIcon.Icon = System.Drawing.SystemIcons.Application;
        }

        // NotificationManager 생성
        var notificationManager = new NotificationManager(
            _notifyIcon,
            settings.SoundEnabled,
            settings.NotificationSound
        );

        // MainWindow 생성 및 ViewModel 설정
        var mainWindow = new MainWindow();
        var viewModel = new MainViewModel(notificationManager);
        mainWindow.DataContext = viewModel;

        MainWindow = mainWindow;
        mainWindow.Show();

        // 테스트: 프로그램 시작 시 알림 표시 (NotifyIcon이 작동하는지 확인)
        try
        {
            System.Threading.Tasks.Task.Delay(1000).ContinueWith(_ =>
            {
                Dispatcher.Invoke(() =>
                {
                    notificationManager.ShowNotification(
                        "PC Timer Ver.0.8",
                        "프로그램이 시작되었습니다. 알림 기능이 정상 작동 중입니다.",
                        System.Windows.Forms.ToolTipIcon.Info
                    );
                });
            });
        }
        catch { }

        // 타이머 자동 시작 확인
        if (settings.AutoStartTimer)
        {
            mainWindow.Loaded += (s, args) =>
            {
                // 비밀번호가 설정되어 있을 때만 자동 시작
                if (!string.IsNullOrEmpty(settings.PasswordHash))
                {
                    viewModel.SetTimer(settings.DefaultTimerMinutes);
                }
            };
        }
    }

    protected override void OnExit(ExitEventArgs e)
    {
        _notifyIcon?.Dispose();
        base.OnExit(e);
    }
}

