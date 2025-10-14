using System.Windows;
using System.Windows.Media;
using GameTimerPro.Services;

namespace GameTimerPro.Views;

public partial class PasswordSetupDialog : Window
{
    private bool _isPasswordVisible = false;
    private bool _isPasswordConfirmVisible = false;

    public string Password => _isPasswordVisible ? PasswordInputVisible.Text : PasswordInput.Password;

    public PasswordSetupDialog()
    {
        InitializeComponent();
        Loaded += (s, e) => PasswordInput.Focus();
    }

    private void SetPasswordButton_Click(object sender, RoutedEventArgs e)
    {
        var password = _isPasswordVisible ? PasswordInputVisible.Text : PasswordInput.Password;
        var confirmPassword = _isPasswordConfirmVisible ? PasswordConfirmInputVisible.Text : PasswordConfirmInput.Password;

        // 유효성 검사
        if (!PasswordManager.ValidatePassword(password, out string errorMessage))
        {
            ErrorMessage.Text = errorMessage;
            return;
        }

        // 비밀번호 확인
        if (password != confirmPassword)
        {
            ErrorMessage.Text = "비밀번호가 일치하지 않습니다.";
            return;
        }

        DialogResult = true;
        Close();
    }

    private void CancelButton_Click(object sender, RoutedEventArgs e)
    {
        DialogResult = false;
        Close();
    }

    private void PasswordInput_PasswordChanged(object sender, RoutedEventArgs e)
    {
        ErrorMessage.Text = string.Empty;

        var password = PasswordInput.Password;
        if (string.IsNullOrEmpty(password))
        {
            PasswordStrengthPanel.Visibility = Visibility.Collapsed;
            CheckPasswordMatch();
            return;
        }

        // 비밀번호 강도 표시
        PasswordStrengthPanel.Visibility = Visibility.Visible;
        int strength = PasswordManager.GetPasswordStrength(password);
        PasswordStrengthBar.Value = strength;

        // 강도에 따른 색상과 텍스트
        if (strength < 30)
        {
            PasswordStrengthBar.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(231, 76, 60)); // 빨강
            PasswordStrengthText.Text = "약함";
            PasswordStrengthText.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(231, 76, 60));
        }
        else if (strength < 60)
        {
            PasswordStrengthBar.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(243, 156, 18)); // 주황
            PasswordStrengthText.Text = "보통";
            PasswordStrengthText.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(243, 156, 18));
        }
        else if (strength < 80)
        {
            PasswordStrengthBar.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(46, 204, 113)); // 녹색
            PasswordStrengthText.Text = "강함";
            PasswordStrengthText.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(46, 204, 113));
        }
        else
        {
            PasswordStrengthBar.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(39, 174, 96)); // 진한 녹색
            PasswordStrengthText.Text = "매우 강함";
            PasswordStrengthText.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(39, 174, 96));
        }

        CheckPasswordMatch();
    }

    private void TogglePasswordButton_Click(object sender, RoutedEventArgs e)
    {
        _isPasswordVisible = !_isPasswordVisible;

        if (_isPasswordVisible)
        {
            // 비밀번호 표시
            PasswordInputVisible.Text = PasswordInput.Password;
            PasswordInput.Visibility = Visibility.Collapsed;
            PasswordInputVisible.Visibility = Visibility.Visible;
            TogglePasswordIcon.Text = "👁‍🗨"; // 눈 감은 아이콘
            PasswordInputVisible.Focus();
            PasswordInputVisible.SelectionStart = PasswordInputVisible.Text.Length;
        }
        else
        {
            // 비밀번호 숨김
            PasswordInput.Password = PasswordInputVisible.Text;
            PasswordInputVisible.Visibility = Visibility.Collapsed;
            PasswordInput.Visibility = Visibility.Visible;
            TogglePasswordIcon.Text = "👁"; // 눈 뜬 아이콘
            PasswordInput.Focus();
        }
    }

    private void TogglePasswordConfirmButton_Click(object sender, RoutedEventArgs e)
    {
        _isPasswordConfirmVisible = !_isPasswordConfirmVisible;

        if (_isPasswordConfirmVisible)
        {
            // 비밀번호 표시
            PasswordConfirmInputVisible.Text = PasswordConfirmInput.Password;
            PasswordConfirmInput.Visibility = Visibility.Collapsed;
            PasswordConfirmInputVisible.Visibility = Visibility.Visible;
            TogglePasswordConfirmIcon.Text = "👁‍🗨"; // 눈 감은 아이콘
            PasswordConfirmInputVisible.Focus();
            PasswordConfirmInputVisible.SelectionStart = PasswordConfirmInputVisible.Text.Length;
        }
        else
        {
            // 비밀번호 숨김
            PasswordConfirmInput.Password = PasswordConfirmInputVisible.Text;
            PasswordConfirmInputVisible.Visibility = Visibility.Collapsed;
            PasswordConfirmInput.Visibility = Visibility.Visible;
            TogglePasswordConfirmIcon.Text = "👁"; // 눈 뜬 아이콘
            PasswordConfirmInput.Focus();
        }
    }

    private void PasswordInputVisible_TextChanged(object sender, System.Windows.Controls.TextChangedEventArgs e)
    {
        // TextBox의 내용을 PasswordBox와 동기화
        if (_isPasswordVisible)
        {
            CheckPasswordMatch();
        }
    }

    private void PasswordConfirmInputVisible_TextChanged(object sender, System.Windows.Controls.TextChangedEventArgs e)
    {
        // TextBox의 내용을 PasswordBox와 동기화
        if (_isPasswordConfirmVisible)
        {
            CheckPasswordMatch();
        }
    }

    private void CheckPasswordMatch()
    {
        var password = _isPasswordVisible ? PasswordInputVisible.Text : PasswordInput.Password;
        var confirmPassword = _isPasswordConfirmVisible ? PasswordConfirmInputVisible.Text : PasswordConfirmInput.Password;

        if (string.IsNullOrEmpty(confirmPassword))
        {
            PasswordMatchIndicator.Text = "";
            PasswordConfirmBorder.BorderBrush = new SolidColorBrush(System.Windows.Media.Color.FromRgb(189, 195, 199)); // 기본 색상
            return;
        }

        if (password == confirmPassword)
        {
            PasswordMatchIndicator.Text = "✓ 일치";
            PasswordMatchIndicator.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(39, 174, 96)); // 녹색
            PasswordConfirmBorder.BorderBrush = new SolidColorBrush(System.Windows.Media.Color.FromRgb(39, 174, 96));
        }
        else
        {
            PasswordMatchIndicator.Text = "✗ 불일치";
            PasswordMatchIndicator.Foreground = new SolidColorBrush(System.Windows.Media.Color.FromRgb(231, 76, 60)); // 빨강
            PasswordConfirmBorder.BorderBrush = new SolidColorBrush(System.Windows.Media.Color.FromRgb(231, 76, 60));
        }
    }
}
