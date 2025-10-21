using System.Configuration;
using System.Data;
using System.Windows;
using System.Windows.Forms;
using GameTimerPro.Data;
using GameTimerPro.Models;
using GameTimerPro.Services;
using GameTimerPro.ViewModels;
using GameTimerPro.Helpers;

namespace GameTimerPro;

/// <summary>
/// Interaction logic for App.xaml
/// </summary>
public partial class App : System.Windows.Application
{
    private NotifyIcon? _notifyIcon;
    private MainWindow? _mainWindow;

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
                // 기본 동적 아이콘 사용
                _notifyIcon.Icon = IconHelper.CreateDefaultIcon();
            }
        }
        catch
        {
            // 아이콘 로드 실패 시 동적 아이콘 사용
            _notifyIcon.Icon = IconHelper.CreateDefaultIcon();
        }

        // 트레이 아이콘 더블클릭 이벤트 (윈도우 복원)
        _notifyIcon.DoubleClick += OnTrayIconDoubleClick;

        // 트레이 아이콘 컨텍스트 메뉴 생성
        var contextMenu = new ContextMenuStrip();

        var showMenuItem = new ToolStripMenuItem("열기");
        showMenuItem.Click += (s, args) => ShowMainWindow();
        showMenuItem.Font = new System.Drawing.Font(showMenuItem.Font, System.Drawing.FontStyle.Bold);

        var hideMenuItem = new ToolStripMenuItem("숨기기");
        hideMenuItem.Click += (s, args) => HideMainWindow();

        var separatorItem = new ToolStripSeparator();

        var exitMenuItem = new ToolStripMenuItem("종료");
        exitMenuItem.Click += (s, args) =>
        {
            _notifyIcon.Visible = false;
            Shutdown();
        };

        contextMenu.Items.Add(showMenuItem);
        contextMenu.Items.Add(hideMenuItem);
        contextMenu.Items.Add(separatorItem);
        contextMenu.Items.Add(exitMenuItem);

        _notifyIcon.ContextMenuStrip = contextMenu;

        // NotificationManager 생성
        var notificationManager = new NotificationManager(
            _notifyIcon,
            settings.SoundEnabled,
            settings.NotificationSound
        );

        // MainWindow 생성 및 ViewModel 설정
        _mainWindow = new MainWindow();
        var viewModel = new MainViewModel(notificationManager);
        _mainWindow.DataContext = viewModel;

        // ViewModel에 NotifyIcon 참조 전달 (아이콘 업데이트용)
        viewModel.SetNotifyIcon(_notifyIcon);

        MainWindow = _mainWindow;
        _mainWindow.Show();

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
            _mainWindow.Loaded += (s, args) =>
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

    /// <summary>
    /// 트레이 아이콘 더블클릭 시 윈도우 복원
    /// </summary>
    private void OnTrayIconDoubleClick(object? sender, EventArgs e)
    {
        ShowMainWindow();
    }

    /// <summary>
    /// 메인 윈도우 표시
    /// </summary>
    public void ShowMainWindow()
    {
        if (_mainWindow != null)
        {
            _mainWindow.Show();
            _mainWindow.WindowState = WindowState.Normal;
            _mainWindow.Activate();
        }
    }

    /// <summary>
    /// 메인 윈도우 숨기기
    /// </summary>
    public void HideMainWindow()
    {
        if (_mainWindow != null)
        {
            _mainWindow.Hide();
        }
    }

    /// <summary>
    /// NotifyIcon 참조 반환 (외부 클래스에서 아이콘 업데이트용)
    /// </summary>
    public NotifyIcon? GetNotifyIcon()
    {
        return _notifyIcon;
    }
}

