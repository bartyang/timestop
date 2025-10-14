using System.Windows;
using System.Windows.Input;

namespace GameTimerPro.Views;

public partial class PasswordDialog : Window
{
    public string Password => PasswordInput.Password;

    public PasswordDialog()
    {
        InitializeComponent();
        Loaded += (s, e) => PasswordInput.Focus();
    }

    private void OkButton_Click(object sender, RoutedEventArgs e)
    {
        if (string.IsNullOrWhiteSpace(PasswordInput.Password))
        {
            ErrorMessage.Text = "비밀번호를 입력해주세요.";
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

    private void PasswordInput_KeyDown(object sender, System.Windows.Input.KeyEventArgs e)
    {
        // 엔터 키를 누르면 확인 버튼 클릭
        if (e.Key == System.Windows.Input.Key.Enter)
        {
            OkButton_Click(sender, e);
        }
    }
}
