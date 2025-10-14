using System;
using System.Windows;
using GameTimerPro.Data;
using GameTimerPro.Models;
using GameTimerPro.Services;
using GameTimerPro.Helpers;

namespace GameTimerPro.Views;

public partial class SettingsWindow : Window
{
    private readonly SettingsRepository _repository;
    private UserSettings _settings = null!;

    public SettingsWindow()
    {
        InitializeComponent();
        _repository = new SettingsRepository();
        LoadSettings();
    }

    private void LoadSettings()
    {
        _settings = _repository.LoadSettings();

        // 비밀번호 상태
        if (string.IsNullOrEmpty(_settings.PasswordHash))
        {
            PasswordStatusText.Text = "⚠️ 비밀번호가 설정되지 않았습니다";
            PasswordStatusText.Foreground = System.Windows.Media.Brushes.OrangeRed;
            SetPasswordButton.Content = "비밀번호 설정";
        }
        else
        {
            PasswordStatusText.Text = "✓ 비밀번호가 설정되어 있습니다";
            PasswordStatusText.Foreground = System.Windows.Media.Brushes.Green;
            SetPasswordButton.Content = "비밀번호 변경";
        }

        // 알림 설정
        Notify10MinCheckBox.IsChecked = _settings.NotifyAt10Min;
        NotifyAtCustomCheckBox.IsChecked = _settings.NotifyAtCustom;
        CustomNotifyMinutesTextBox.Text = _settings.CustomNotifyMinutes.ToString();
        SoundEnabledCheckBox.IsChecked = _settings.SoundEnabled;
        NotificationSoundComboBox.SelectedIndex = _settings.NotificationSound;

        // 일반 설정
        AutoStartCheckBox.IsChecked = _settings.AutoStart;
        AutoStartTimerCheckBox.IsChecked = _settings.AutoStartTimer;
        MinimizeToTrayCheckBox.IsChecked = _settings.MinimizeToTray;

        // 기본 타이머
        DefaultTimerTextBox.Text = _settings.DefaultTimerMinutes.ToString();

        // 잠금 화면 메시지
        LockScreenMessageTextBox.Text = _settings.LockScreenMessage;
    }

    private void SetPasswordButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new PasswordSetupDialog { Owner = this };

        if (dialog.ShowDialog() == true)
        {
            // 비밀번호 해싱 및 저장
            _settings.PasswordHash = PasswordManager.HashPassword(dialog.Password);
            _repository.SaveSettings(_settings);

            System.Windows.MessageBox.Show(
                "비밀번호가 설정되었습니다.",
                "성공",
                MessageBoxButton.OK,
                MessageBoxImage.Information
            );

            LoadSettings();
        }
    }

    private void SaveButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            // 유효성 검사
            if (!int.TryParse(DefaultTimerTextBox.Text, out int defaultTimer) || defaultTimer < 1 || defaultTimer > 600)
            {
                System.Windows.MessageBox.Show(
                    "기본 타이머 시간은 1~600분 사이여야 합니다.",
                    "입력 오류",
                    MessageBoxButton.OK,
                    MessageBoxImage.Warning
                );
                return;
            }

            // 사용자 정의 알림 시간 검증
            if (NotifyAtCustomCheckBox.IsChecked == true)
            {
                if (!int.TryParse(CustomNotifyMinutesTextBox.Text, out int customMinutes) || customMinutes < 1 || customMinutes > 60)
                {
                    System.Windows.MessageBox.Show(
                        "사용자 정의 알림 시간은 1~60분 사이여야 합니다.",
                        "입력 오류",
                        MessageBoxButton.OK,
                        MessageBoxImage.Warning
                    );
                    return;
                }
                _settings.CustomNotifyMinutes = customMinutes;
            }

            // 설정 저장
            _settings.NotifyAt10Min = Notify10MinCheckBox.IsChecked == true;
            _settings.NotifyAtCustom = NotifyAtCustomCheckBox.IsChecked == true;
            _settings.SoundEnabled = SoundEnabledCheckBox.IsChecked == true;
            _settings.NotificationSound = NotificationSoundComboBox.SelectedIndex;
            _settings.AutoStart = AutoStartCheckBox.IsChecked == true;
            _settings.AutoStartTimer = AutoStartTimerCheckBox.IsChecked == true;
            _settings.MinimizeToTray = MinimizeToTrayCheckBox.IsChecked == true;
            _settings.DefaultTimerMinutes = defaultTimer;
            _settings.LockScreenMessage = LockScreenMessageTextBox.Text;

            _repository.SaveSettings(_settings);

            System.Windows.MessageBox.Show(
                "설정이 저장되었습니다.",
                "성공",
                MessageBoxButton.OK,
                MessageBoxImage.Information
            );

            DialogResult = true;
            Close();
        }
        catch (Exception ex)
        {
            System.Windows.MessageBox.Show(
                $"설정 저장 중 오류가 발생했습니다:\n{ex.Message}",
                "오류",
                MessageBoxButton.OK,
                MessageBoxImage.Error
            );
        }
    }

    private void CancelButton_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = false;
        Close();
    }

    private void AutoStartCheckBox_Changed(object sender, RoutedEventArgs e)
    {
        try
        {
            if (AutoStartCheckBox.IsChecked == true)
            {
                StartupManager.EnableAutoStart();
            }
            else
            {
                StartupManager.DisableAutoStart();
            }
        }
        catch (Exception ex)
        {
            System.Windows.MessageBox.Show(
                $"자동 시작 설정 중 오류가 발생했습니다:\n{ex.Message}",
                "오류",
                MessageBoxButton.OK,
                MessageBoxImage.Error
            );

            // 체크박스를 원래 상태로 복원
            AutoStartCheckBox.IsChecked = StartupManager.IsAutoStartEnabled();
        }
    }

    private void NotifyAtCustomCheckBox_Changed(object sender, RoutedEventArgs e)
    {
        // 체크박스 상태에 따라 TextBox 활성화/비활성화는 바인딩으로 자동 처리됨
    }

    private void SoundEnabledCheckBox_Changed(object sender, RoutedEventArgs e)
    {
        // 체크박스 상태에 따라 미리듣기 버튼 활성화/비활성화는 바인딩으로 자동 처리됨
    }

    private void TestSoundButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            // 선택된 소리 재생
            PlayNotificationSound(NotificationSoundComboBox.SelectedIndex);
        }
        catch (Exception ex)
        {
            System.Windows.MessageBox.Show(
                $"소리 재생 중 오류가 발생했습니다:\n{ex.Message}",
                "오류",
                MessageBoxButton.OK,
                MessageBoxImage.Error
            );
        }
    }

    private void PlayNotificationSound(int soundIndex)
    {
        switch (soundIndex)
        {
            case 0:
                System.Media.SystemSounds.Beep.Play();
                break;
            case 1:
                System.Media.SystemSounds.Asterisk.Play();
                break;
            case 2:
                System.Media.SystemSounds.Exclamation.Play();
                break;
            case 3:
                System.Media.SystemSounds.Hand.Play();
                break;
            case 4:
                System.Media.SystemSounds.Question.Play();
                break;
            default:
                System.Media.SystemSounds.Beep.Play();
                break;
        }
    }
}
