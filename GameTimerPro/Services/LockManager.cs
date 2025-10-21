using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Forms;
using GameTimerPro.Helpers;
using GameTimerPro.Views;

namespace GameTimerPro.Services;

public class LockManager : IDisposable
{
    private readonly List<Window> _lockWindows = new();
    private KeyboardHook? _keyboardHook;
    private MouseHook? _mouseHook;
    private bool _isLocked;
    private string? _passwordHash;
    private string? _customMessage;

    public event EventHandler? Locked;
    public event EventHandler? Unlocked;

    public bool IsLocked => _isLocked;

    /// <summary>
    /// 화면을 잠급니다.
    /// </summary>
    public void LockScreen(string? passwordHash = null, string? customMessage = null)
    {
        if (_isLocked)
            return;

        _passwordHash = passwordHash;
        _customMessage = customMessage;

        // 비밀번호 확인
        if (string.IsNullOrEmpty(_passwordHash))
        {
            System.Windows.Application.Current.Dispatcher.Invoke(() =>
            {
                System.Windows.MessageBox.Show(
                    "비밀번호가 설정되지 않아 잠금 기능을 사용할 수 없습니다.\n설정에서 비밀번호를 먼저 설정해주세요.",
                    "잠금 실패",
                    MessageBoxButton.OK,
                    MessageBoxImage.Warning
                );
            });
            return;
        }

        try
        {
            // 키보드/마우스 훅 설치
            _keyboardHook = new KeyboardHook();
            _keyboardHook.Install();

            _mouseHook = new MouseHook();
            _mouseHook.Install();

            _isLocked = true;

            // 모든 화면에 잠금 창 생성
            CreateLockWindows();

            Locked?.Invoke(this, EventArgs.Empty);
        }
        catch (Exception ex)
        {
            // 오류 발생 시 정리
            _isLocked = false;
            _keyboardHook?.Uninstall();
            _keyboardHook?.Dispose();
            _mouseHook?.Uninstall();
            _mouseHook?.Dispose();

            System.Windows.Application.Current.Dispatcher.Invoke(() =>
            {
                System.Windows.MessageBox.Show(
                    $"화면 잠금 중 오류가 발생했습니다:\n{ex.Message}",
                    "오류",
                    MessageBoxButton.OK,
                    MessageBoxImage.Error
                );
            });
        }
    }

    /// <summary>
    /// 화면 잠금을 해제합니다.
    /// </summary>
    public void UnlockScreen()
    {
        if (!_isLocked)
            return;

        try
        {
            // 훅 제거
            _keyboardHook?.Uninstall();
            _keyboardHook?.Dispose();
            _keyboardHook = null;

            _mouseHook?.Uninstall();
            _mouseHook?.Dispose();
            _mouseHook = null;

            // 잠금 창 닫기
            CloseLockWindows();

            _isLocked = false;
            Unlocked?.Invoke(this, EventArgs.Empty);
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException($"Failed to unlock screen: {ex.Message}", ex);
        }
    }

    private void CreateLockWindows()
    {
        System.Windows.Application.Current.Dispatcher.Invoke(() =>
        {
            // 주 모니터에 LockScreen 표시 (_passwordHash는 null이 아님을 보장)
            var lockScreen = new LockScreen(_passwordHash!, _customMessage);

            // 잠금 해제 성공 이벤트
            lockScreen.UnlockSuccessful += (s, e) =>
            {
                UnlockScreen();
            };

            _lockWindows.Add(lockScreen);
            lockScreen.ShowDialog();
        });
    }

    private void CloseLockWindows()
    {
        foreach (var window in _lockWindows)
        {
            try
            {
                System.Windows.Application.Current.Dispatcher.Invoke(() =>
                {
                    window.Close();
                });
            }
            catch
            {
                // 무시
            }
        }

        _lockWindows.Clear();
    }

    public void Dispose()
    {
        UnlockScreen();
    }
}
