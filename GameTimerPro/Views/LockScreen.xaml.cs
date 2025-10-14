using System;
using System.Windows;
using System.Windows.Input;
using GameTimerPro.Services;

namespace GameTimerPro.Views;

public partial class LockScreen : Window
{
    private readonly string _passwordHash;
    private int _failedAttempts = 0;
    private const int MaxFailedAttempts = 5;

    public event EventHandler? UnlockSuccessful;

    public LockScreen(string passwordHash, string? customMessage = null)
    {
        InitializeComponent();

        _passwordHash = passwordHash ?? throw new ArgumentNullException(nameof(passwordHash));

        if (!string.IsNullOrEmpty(customMessage))
        {
            MainMessage.Text = customMessage;
        }

        TimeInfo.Text = $"잠금 시간: {DateTime.Now:yyyy-MM-dd HH:mm:ss}";
        Loaded += (s, e) => PasswordInput.Focus();

        // 닫기 이벤트 방지
        Closing += (s, e) =>
        {
            // 다이얼로그 결과가 true가 아니면 닫기 취소
            if (DialogResult != true)
            {
                e.Cancel = true;
            }
        };
    }

    private void UnlockButton_Click(object sender, RoutedEventArgs e)
    {
        TryUnlock();
    }

    private void TryUnlock()
    {
        var password = PasswordInput.Password;

        if (string.IsNullOrWhiteSpace(password))
        {
            ErrorMessage.Text = "비밀번호를 입력해주세요.";
            return;
        }

        // 비밀번호 검증
        if (PasswordManager.VerifyPassword(password, _passwordHash))
        {
            ErrorMessage.Text = "잠금 해제 중...";
            ErrorMessage.Foreground = System.Windows.Media.Brushes.Green;

            // 잠금 해제 성공
            DialogResult = true;
            UnlockSuccessful?.Invoke(this, EventArgs.Empty);
            Close();
        }
        else
        {
            _failedAttempts++;
            PasswordInput.Clear();

            if (_failedAttempts >= MaxFailedAttempts)
            {
                ErrorMessage.Text = $"비밀번호를 {MaxFailedAttempts}회 틀렸습니다. 계속 시도할 수 있지만 기록됩니다.";
                FailedAttemptsInfo.Text = $"⚠️ 실패 횟수: {_failedAttempts}회";
            }
            else
            {
                ErrorMessage.Text = $"비밀번호가 올바르지 않습니다. (남은 시도: {MaxFailedAttempts - _failedAttempts}회)";
                FailedAttemptsInfo.Text = $"실패 횟수: {_failedAttempts}회";
            }
        }
    }

    private void PasswordInput_PasswordChanged(object sender, RoutedEventArgs e)
    {
        // 입력 중에는 오류 메시지 지우기
        if (!string.IsNullOrEmpty(ErrorMessage.Text) && !ErrorMessage.Text.Contains("실패 횟수"))
        {
            ErrorMessage.Text = string.Empty;
        }
    }

    private void Window_KeyDown(object sender, System.Windows.Input.KeyEventArgs e)
    {
        // 엔터 키로 잠금 해제 시도
        if (e.Key == System.Windows.Input.Key.Enter)
        {
            TryUnlock();
        }

#if DEBUG
        // 디버그 모드에서는 F12로 강제 해제
        if (e.Key == System.Windows.Input.Key.F12)
        {
            DialogResult = true;
            Close();
        }
#endif
    }

    public int FailedAttempts => _failedAttempts;
}
