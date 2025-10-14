namespace GameTimerPro.Models;

public class UserSettings
{
    /// <summary>
    /// 기본 타이머 시간 (분)
    /// </summary>
    public int DefaultTimerMinutes { get; set; } = 60;

    /// <summary>
    /// 10분 전 알림 사용 여부
    /// </summary>
    public bool NotifyAt10Min { get; set; } = true;

    /// <summary>
    /// 사용자 정의 알림 사용 여부
    /// </summary>
    public bool NotifyAtCustom { get; set; } = true;

    /// <summary>
    /// 사용자 정의 알림 시간 (분)
    /// </summary>
    public int CustomNotifyMinutes { get; set; } = 1;

    /// <summary>
    /// 알림 소리 사용 여부
    /// </summary>
    public bool SoundEnabled { get; set; } = true;

    /// <summary>
    /// 알림 소리 종류 (0: Beep, 1: Asterisk, 2: Exclamation, 3: Hand, 4: Question)
    /// </summary>
    public int NotificationSound { get; set; } = 0;

    /// <summary>
    /// 윈도우 시작 시 자동 실행
    /// </summary>
    public bool AutoStart { get; set; } = false;

    /// <summary>
    /// 프로그램 시작 시 타이머 자동 시작
    /// </summary>
    public bool AutoStartTimer { get; set; } = false;

    /// <summary>
    /// 비밀번호 해시
    /// </summary>
    public string? PasswordHash { get; set; }

    /// <summary>
    /// 긴급 비밀번호 해시
    /// </summary>
    public string? EmergencyPasswordHash { get; set; }

    /// <summary>
    /// 마지막으로 사용한 타이머 시간 (분)
    /// </summary>
    public int LastUsedTimerMinutes { get; set; } = 60;

    /// <summary>
    /// 어두운 테마 사용 여부
    /// </summary>
    public bool DarkTheme { get; set; } = false;

    /// <summary>
    /// 최소화 시 트레이로 이동
    /// </summary>
    public bool MinimizeToTray { get; set; } = true;

    /// <summary>
    /// 잠금 화면 메시지
    /// </summary>
    public string LockScreenMessage { get; set; } = "시간이 종료되었습니다";
}
