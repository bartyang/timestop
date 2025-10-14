using System;
using System.Diagnostics;
using System.Runtime.InteropServices;

namespace GameTimerPro.Helpers;

public class MouseHook : IDisposable
{
    private const int WH_MOUSE_LL = 14;

    private IntPtr _hookID = IntPtr.Zero;
    private LowLevelMouseProc? _proc;
    private bool _isEnabled = false;

    [DllImport("user32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    private static extern IntPtr SetWindowsHookEx(int idHook,
        LowLevelMouseProc lpfn, IntPtr hMod, uint dwThreadId);

    [DllImport("user32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool UnhookWindowsHookEx(IntPtr hhk);

    [DllImport("user32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    private static extern IntPtr CallNextHookEx(IntPtr hhk, int nCode,
        IntPtr wParam, IntPtr lParam);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr GetModuleHandle(string? lpModuleName);

    private delegate IntPtr LowLevelMouseProc(int nCode,
        IntPtr wParam, IntPtr lParam);

    [StructLayout(LayoutKind.Sequential)]
    private struct POINT
    {
        public int x;
        public int y;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MSLLHOOKSTRUCT
    {
        public POINT pt;
        public uint mouseData;
        public uint flags;
        public uint time;
        public IntPtr dwExtraInfo;
    }

    public event EventHandler? MouseMoved;
    public event EventHandler? MouseClicked;

    public void Install()
    {
        if (_isEnabled)
            return;

        _proc = HookCallback;
        using var curProcess = Process.GetCurrentProcess();
        using var curModule = curProcess.MainModule;

        if (curModule != null)
        {
            _hookID = SetWindowsHookEx(WH_MOUSE_LL, _proc,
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
        if (nCode >= 0)
        {
            // 마우스 이벤트 감지만 하고 차단하지 않음
            // 필요시 특정 이벤트 차단 가능

            const int WM_MOUSEMOVE = 0x0200;
            const int WM_LBUTTONDOWN = 0x0201;
            const int WM_RBUTTONDOWN = 0x0204;

            if (wParam == (IntPtr)WM_MOUSEMOVE)
            {
                MouseMoved?.Invoke(this, EventArgs.Empty);
            }
            else if (wParam == (IntPtr)WM_LBUTTONDOWN || wParam == (IntPtr)WM_RBUTTONDOWN)
            {
                MouseClicked?.Invoke(this, EventArgs.Empty);
            }
        }

        return CallNextHookEx(_hookID, nCode, wParam, lParam);
    }

    public bool IsEnabled => _isEnabled;

    public void Dispose()
    {
        Uninstall();
    }
}
