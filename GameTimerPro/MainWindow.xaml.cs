using System.Text;
using System.Text.RegularExpressions;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Navigation;
using System.Windows.Shapes;
using GameTimerPro.ViewModels;
using GameTimerPro.Views;
using MessageBox = System.Windows.MessageBox;

namespace GameTimerPro;

/// <summary>
/// Interaction logic for MainWindow.xaml
/// </summary>
public partial class MainWindow : Window
{
    private MainViewModel? ViewModel => DataContext as MainViewModel;

    public MainWindow()
    {
        InitializeComponent();
        Loaded += MainWindow_Loaded;
        StateChanged += MainWindow_StateChanged;
    }

    /// <summary>
    /// 윈도우 상태 변경 시 처리 (최소화 시 트레이로 이동)
    /// </summary>
    private void MainWindow_StateChanged(object? sender, EventArgs e)
    {
        if (ViewModel == null) return;

        // MinimizeToTray 설정이 true이고, 최소화되었을 때 트레이로 숨김
        if (ViewModel.Settings.MinimizeToTray && WindowState == WindowState.Minimized)
        {
            Hide();

            // 트레이로 최소화되었다는 알림
            if (System.Windows.Application.Current is App app)
            {
                var notifyIcon = app.GetNotifyIcon();
                if (notifyIcon != null)
                {
                    notifyIcon.ShowBalloonTip(
                        2000,
                        "PC Timer",
                        "트레이로 최소화되었습니다. 더블클릭하여 다시 열 수 있습니다.",
                        System.Windows.Forms.ToolTipIcon.Info
                    );
                }
            }
        }
    }

    private void MainWindow_Loaded(object sender, RoutedEventArgs e)
    {
        // 설정에서 기본 타이머 시간 불러와서 입력 필드에 설정
        if (ViewModel != null)
        {
            int defaultMinutes = ViewModel.Settings.DefaultTimerMinutes;
            int hours = defaultMinutes / 60;
            int minutes = defaultMinutes % 60;

            HoursInput.Text = hours.ToString();
            MinutesInput.Text = minutes.ToString();

            // 잠금 해제 이벤트 구독
            ViewModel.ScreenUnlocked += ViewModel_ScreenUnlocked;
        }
    }

    private void ViewModel_ScreenUnlocked(object? sender, EventArgs e)
    {
        // UI 스레드에서 버튼 초기화
        Dispatcher.Invoke(() =>
        {
            // 버튼 상태 완전 초기화
            StartButton.IsEnabled = true;
            StartButton.Content = "시작";
            PauseButton.IsEnabled = false;
            PauseButton.Content = "일시정지";
            HoursInput.IsEnabled = true;
            MinutesInput.IsEnabled = true;

            // 기본 타이머 시간으로 재설정
            if (ViewModel != null)
            {
                int defaultMinutes = ViewModel.Settings.DefaultTimerMinutes;
                int hours = defaultMinutes / 60;
                int minutes = defaultMinutes % 60;

                HoursInput.Text = hours.ToString();
                MinutesInput.Text = minutes.ToString();

                // 남은 시간 00:00:00으로 초기화
                ViewModel.StopTimerFromExternal();
            }

            // 윈도우가 숨겨져 있다면 다시 표시
            if (!this.IsVisible)
            {
                this.Show();
            }

            // 윈도우를 정상 상태로 복원
            if (this.WindowState == WindowState.Minimized)
            {
                this.WindowState = WindowState.Normal;
            }

            // 윈도우를 활성화하여 포커스
            this.Activate();
            this.Focus();
        });
    }

    private void NumberValidation_PreviewTextInput(object sender, TextCompositionEventArgs e)
    {
        // 숫자만 입력 가능
        Regex regex = new Regex("[^0-9]+");
        e.Handled = regex.IsMatch(e.Text);
    }

    private void HoursInput_LostFocus(object sender, RoutedEventArgs e)
    {
        ValidateHoursInput();
    }

    private void MinutesInput_LostFocus(object sender, RoutedEventArgs e)
    {
        ValidateMinutesInput();
    }

    private void ValidateHoursInput()
    {
        if (string.IsNullOrWhiteSpace(HoursInput.Text))
        {
            HoursInput.Text = "0";
            return;
        }

        if (int.TryParse(HoursInput.Text, out int hours))
        {
            if (hours < 0)
            {
                HoursInput.Text = "0";
            }
            else if (hours > 12)
            {
                HoursInput.Text = "12";
                MessageBox.Show("시간은 최대 12시간까지 설정 가능합니다.", "입력 오류", MessageBoxButton.OK, MessageBoxImage.Warning);
            }
        }
        else
        {
            HoursInput.Text = "0";
        }
    }

    private void ValidateMinutesInput()
    {
        if (string.IsNullOrWhiteSpace(MinutesInput.Text))
        {
            MinutesInput.Text = "0";
            return;
        }

        if (int.TryParse(MinutesInput.Text, out int minutes))
        {
            if (minutes < 0)
            {
                MinutesInput.Text = "0";
            }
            else if (minutes > 59)
            {
                MinutesInput.Text = "59";
                MessageBox.Show("분은 0~59 사이의 값을 입력해주세요.", "입력 오류", MessageBoxButton.OK, MessageBoxImage.Warning);
            }
        }
        else
        {
            MinutesInput.Text = "0";
        }
    }

    private void QuickSet30_Click(object sender, RoutedEventArgs e)
    {
        HoursInput.Text = "0";
        MinutesInput.Text = "30";
    }

    private void QuickSet60_Click(object sender, RoutedEventArgs e)
    {
        HoursInput.Text = "1";
        MinutesInput.Text = "0";
    }

    private void QuickSet120_Click(object sender, RoutedEventArgs e)
    {
        HoursInput.Text = "2";
        MinutesInput.Text = "0";
    }

    private void QuickSet180_Click(object sender, RoutedEventArgs e)
    {
        HoursInput.Text = "3";
        MinutesInput.Text = "0";
    }

    private void StartButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;

        // 일시정지 상태라면 재개
        if (ViewModel.IsTimerPaused)
        {
            ViewModel.ResumeTimerFromExternal();
            StartButton.Content = "시작";
            StartButton.IsEnabled = false;
            PauseButton.IsEnabled = true;
            PauseButton.Content = "일시정지";
            return;
        }

        if (string.IsNullOrWhiteSpace(HoursInput.Text))
            HoursInput.Text = "0";
        if (string.IsNullOrWhiteSpace(MinutesInput.Text))
            MinutesInput.Text = "0";

        int hours = int.Parse(HoursInput.Text);
        int minutes = int.Parse(MinutesInput.Text);

        int totalMinutes = hours * 60 + minutes;

        if (totalMinutes <= 0)
        {
            MessageBox.Show("시간을 1분 이상 설정해주세요.", "알림", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (totalMinutes > 720) // 12시간 제한
        {
            MessageBox.Show("최대 12시간까지 설정 가능합니다.", "알림", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        // ViewModel에 시간 설정 전달
        ViewModel?.SetTimer(totalMinutes);

        // 버튼 상태 변경
        StartButton.IsEnabled = false;
        PauseButton.IsEnabled = true;
        PauseButton.Content = "일시정지";
        HoursInput.IsEnabled = false;
        MinutesInput.IsEnabled = false;
    }

    private void PauseButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;

        // 일시정지 - 비밀번호 확인
        var passwordDialog = new PasswordDialog
        {
            Owner = this
        };

        if (passwordDialog.ShowDialog() == true)
        {
            ViewModel.PauseTimerFromExternal();
            PauseButton.IsEnabled = false;
            StartButton.IsEnabled = true;
            StartButton.Content = "재개";
        }
    }

    private void ResetButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;

        // 비밀번호 확인
        var passwordDialog = new PasswordDialog
        {
            Owner = this
        };

        if (passwordDialog.ShowDialog() == true)
        {
            // 타이머 중지 (실행 중이라면)
            if (ViewModel.IsTimerRunning || ViewModel.IsTimerPaused)
            {
                ViewModel.StopTimerFromExternal();
            }

            // 기본 타이머 시간으로 재설정
            int defaultMinutes = ViewModel.Settings.DefaultTimerMinutes;
            int hours = defaultMinutes / 60;
            int minutes = defaultMinutes % 60;

            HoursInput.Text = hours.ToString();
            MinutesInput.Text = minutes.ToString();

            // 버튼 상태 초기화
            StartButton.IsEnabled = true;
            StartButton.Content = "시작";
            PauseButton.IsEnabled = false;
            PauseButton.Content = "일시정지";
            HoursInput.IsEnabled = true;
            MinutesInput.IsEnabled = true;

            MessageBox.Show("초기화되었습니다.", "알림", MessageBoxButton.OK, MessageBoxImage.Information);
        }
    }

    private void Exit_Click(object sender, RoutedEventArgs e)
    {
        // 타이머 실행 중이면 확인 메시지 표시
        if (ViewModel != null && ViewModel.IsTimerRunning)
        {
            var result = MessageBox.Show(
                "타이머가 실행 중입니다. 정말 종료하시겠습니까?",
                "종료 확인",
                MessageBoxButton.YesNo,
                MessageBoxImage.Question
            );

            if (result != MessageBoxResult.Yes)
                return;
        }

        System.Windows.Application.Current.Shutdown();
    }

    private void About_Click(object sender, RoutedEventArgs e)
    {
        var aboutWindow = new AboutWindow
        {
            Owner = this
        };
        aboutWindow.ShowDialog();
    }
}
