using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace GameTimerPro.Helpers;

public class KeyboardHook : IDisposable
{
    private const int WH_KEYBOARD_LL = 13;
    private const int WM_KEYDOWN = 0x0100;

    private IntPtr _hookID = IntPtr.Zero;
    private LowLevelKeyboardProc? _proc;
    private bool _isEnabled = false;

    [DllImport("user32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    private static extern IntPtr SetWindowsHookEx(int idHook,
        LowLevelKeyboardProc lpfn, IntPtr hMod, uint dwThreadId);

    [DllImport("user32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool UnhookWindowsHookEx(IntPtr hhk);

    [DllImport("user32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    private static extern IntPtr CallNextHookEx(IntPtr hhk, int nCode,
        IntPtr wParam, IntPtr lParam);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr GetModuleHandle(string? lpModuleName);

    private delegate IntPtr LowLevelKeyboardProc(int nCode,
        IntPtr wParam, IntPtr lParam);

    public event EventHandler<Keys>? KeyPressed;

    public void Install()
    {
        if (_isEnabled)
            return;

        _proc = HookCallback;
        using var curProcess = Process.GetCurrentProcess();
        using var curModule = curProcess.MainModule;

        if (curModule != null)
        {
            _hookID = SetWindowsHookEx(WH_KEYBOARD_LL, _proc,
                GetModuleHandle(curModule.ModuleName), 0);
            _isEnabled = true;
        }
    }

    public void Uninstall()
    {
        if (!_isEnabled || _hookID == IntPtr.Zero)
            return;

        UnhookWindowsHookEx(_hookID);
        _hookID = IntPtr.Zero;
        _isEnabled = false;
    }

    private IntPtr HookCallback(int nCode, IntPtr wParam, IntPtr lParam)
    {
        if (nCode >= 0 && wParam == (IntPtr)WM_KEYDOWN)
        {
            int vkCode = Marshal.ReadInt32(lParam);
            Keys key = (Keys)vkCode;

            // 이벤트 발생
            KeyPressed?.Invoke(this, key);

            // 차단할 키 조합
            if (ShouldBlockKey(key))
            {
                return (IntPtr)1; // 키 입력 차단
            }
        }

        return CallNextHookEx(_hookID, nCode, wParam, lParam);
    }

    private bool ShouldBlockKey(Keys key)
    {
        var modifiers = Control.ModifierKeys;

        // Windows 키
        if (key == Keys.LWin || key == Keys.RWin)
            return true;

        // Alt + Tab (작업 전환)
        if (key == Keys.Tab && modifiers.HasFlag(Keys.Alt))
            return true;

        // Ctrl + Escape (시작 메뉴)
        if (key == Keys.Escape && modifiers.HasFlag(Keys.Control))
            return true;

        // Alt + F4 (창 닫기)
        if (key == Keys.F4 && modifiers.HasFlag(Keys.Alt))
            return true;

        // Ctrl + Shift + Escape (작업 관리자)
        if (key == Keys.Escape && modifiers.HasFlag(Keys.Control) && modifiers.HasFlag(Keys.Shift))
            return true;

        // Ctrl + Alt + Delete는 OS 레벨에서 처리되어 차단 불가능

#if DEBUG
        // 디버그 모드에서는 F12로 해제 가능
        if (key == Keys.F12)
            return false;
#endif

        return false;
    }

    public bool IsEnabled => _isEnabled;

    public void Dispose()
    {
        Uninstall();
    }
}
