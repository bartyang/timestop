using System;
using System.Media;
using System.Windows.Forms;

namespace GameTimerPro.Services;

public class NotificationManager
{
    private readonly NotifyIcon _notifyIcon;
    private readonly bool _soundEnabled;
    private readonly int _notificationSound;

    public NotificationManager(NotifyIcon notifyIcon, bool soundEnabled = true, int notificationSound = 0)
    {
        _notifyIcon = notifyIcon ?? throw new ArgumentNullException(nameof(notifyIcon));
        _soundEnabled = soundEnabled;
        _notificationSound = notificationSound;
    }

    /// <summary>
    /// 알림을 표시합니다.
    /// </summary>
    public void ShowNotification(string title, string message,
        ToolTipIcon icon = ToolTipIcon.Info, bool playSound = false, int duration = 5000)
    {
        // NotifyIcon이 보이는지 확인
        if (!_notifyIcon.Visible)
        {
            _notifyIcon.Visible = true;
        }

        // 풍선 알림 표시 (소리 설정과 무관하게 항상 표시)
        _notifyIcon.ShowBalloonTip(duration, title, message, icon);

        // 소리 재생 (설정에 따라)
        if (playSound && _soundEnabled)
        {
            PlayNotificationSound();
        }
    }

    /// <summary>
    /// 10분 전 알림
    /// </summary>
    public void Show10MinuteAlert()
    {
        ShowNotification(
            "시간 알림",
            "10분 후 화면이 잠깁니다.",
            ToolTipIcon.Warning,
            playSound: true
        );
    }

    /// <summary>
    /// 사용자 정의 시간 알림
    /// </summary>
    public void ShowCustomAlert(int minutes)
    {
        ShowNotification(
            "시간 알림",
            $"{minutes}분 후 화면이 잠깁니다.\n작업을 저장하세요.",
            ToolTipIcon.Warning,
            playSound: true
        );
    }

    /// <summary>
    /// 최종 경고 (30초 전)
    /// </summary>
    public void ShowFinalAlert()
    {
        ShowNotification(
            "⚠️ 최종 경고 ⚠️",
            "30초 후 화면이 잠깁니다!\n모든 작업을 저장하세요!",
            ToolTipIcon.Error,
            playSound: true,
            duration: 10000  // 10초간 표시
        );
    }

    /// <summary>
    /// 타이머 시작 알림
    /// </summary>
    public void ShowTimerStarted(TimeSpan duration)
    {
        ShowNotification(
            "타이머 시작",
            $"{duration.TotalMinutes:0}분 타이머가 시작되었습니다.",
            ToolTipIcon.Info
        );
    }

    /// <summary>
    /// 타이머 일시정지 알림
    /// </summary>
    public void ShowTimerPaused()
    {
        ShowNotification(
            "타이머 일시정지",
            "타이머가 일시정지되었습니다.",
            ToolTipIcon.Info
        );
    }

    /// <summary>
    /// 타이머 재개 알림
    /// </summary>
    public void ShowTimerResumed()
    {
        ShowNotification(
            "타이머 재개",
            "타이머가 재개되었습니다.",
            ToolTipIcon.Info
        );
    }

    /// <summary>
    /// 타이머 중지 알림
    /// </summary>
    public void ShowTimerStopped()
    {
        ShowNotification(
            "타이머 중지",
            "타이머가 중지되었습니다.",
            ToolTipIcon.Info
        );
    }

    /// <summary>
    /// 화면 잠금 알림
    /// </summary>
    public void ShowScreenLocked()
    {
        ShowNotification(
            "🔒 타이머 종료",
            "설정한 시간이 종료되어 화면이 잠겼습니다.\n비밀번호를 입력하여 잠금을 해제하세요.",
            ToolTipIcon.Warning,
            playSound: true,
            duration: 8000  // 8초간 표시
        );
    }

    /// <summary>
    /// 화면 잠금 해제 알림
    /// </summary>
    public void ShowScreenUnlocked()
    {
        ShowNotification(
            "화면 잠금 해제",
            "화면 잠금이 해제되었습니다.",
            ToolTipIcon.Info
        );
    }

    /// <summary>
    /// 오류 알림
    /// </summary>
    public void ShowError(string message)
    {
        ShowNotification(
            "오류",
            message,
            ToolTipIcon.Error,
            playSound: true
        );
    }

    /// <summary>
    /// 알림 소리 재생
    /// </summary>
    private void PlayNotificationSound()
    {
        try
        {
            switch (_notificationSound)
            {
                case 0:
                    SystemSounds.Beep.Play();
                    break;
                case 1:
                    SystemSounds.Asterisk.Play();
                    break;
                case 2:
                    SystemSounds.Exclamation.Play();
                    break;
                case 3:
                    SystemSounds.Hand.Play();
                    break;
                case 4:
                    SystemSounds.Question.Play();
                    break;
                default:
                    SystemSounds.Beep.Play();
                    break;
            }
        }
        catch
        {
            // 소리 재생 실패는 무시
        }
    }
}
