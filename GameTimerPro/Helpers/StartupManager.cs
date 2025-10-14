using System;
using System.Diagnostics;
using Microsoft.Win32;

namespace GameTimerPro.Helpers;

public static class StartupManager
{
    private const string AppName = "GameTimerPro";
    private static readonly string RegistryKeyPath = @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run";

    /// <summary>
    /// 윈도우 시작 시 자동 실행을 활성화합니다.
    /// </summary>
    public static void EnableAutoStart()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(RegistryKeyPath, true);
            if (key != null)
            {
                var exePath = Process.GetCurrentProcess().MainModule?.FileName;
                if (!string.IsNullOrEmpty(exePath))
                {
                    key.SetValue(AppName, $"\"{exePath}\"");
                }
            }
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException($"Failed to enable auto-start: {ex.Message}", ex);
        }
    }

    /// <summary>
    /// 윈도우 시작 시 자동 실행을 비활성화합니다.
    /// </summary>
    public static void DisableAutoStart()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(RegistryKeyPath, true);
            key?.DeleteValue(AppName, false);
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException($"Failed to disable auto-start: {ex.Message}", ex);
        }
    }

    /// <summary>
    /// 자동 실행이 활성화되어 있는지 확인합니다.
    /// </summary>
    public static bool IsAutoStartEnabled()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(RegistryKeyPath, false);
            return key?.GetValue(AppName) != null;
        }
        catch
        {
            return false;
        }
    }

    /// <summary>
    /// 자동 실행 설정을 토글합니다.
    /// </summary>
    public static void ToggleAutoStart()
    {
        if (IsAutoStartEnabled())
        {
            DisableAutoStart();
        }
        else
        {
            EnableAutoStart();
        }
    }
}
