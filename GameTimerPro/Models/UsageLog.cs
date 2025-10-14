using System;

namespace GameTimerPro.Models;

public class UsageLog
{
    /// <summary>
    /// 로그 ID
    /// </summary>
    public Guid Id { get; set; } = Guid.NewGuid();

    /// <summary>
    /// 타이머 시작 시간
    /// </summary>
    public DateTime StartTime { get; set; }

    /// <summary>
    /// 타이머 종료 시간
    /// </summary>
    public DateTime? EndTime { get; set; }

    /// <summary>
    /// 설정된 지속 시간
    /// </summary>
    public TimeSpan Duration { get; set; }

    /// <summary>
    /// 실제 사용 시간
    /// </summary>
    public TimeSpan ActualUsage { get; set; }

    /// <summary>
    /// 일시정지 횟수
    /// </summary>
    public int PauseCount { get; set; }

    /// <summary>
    /// 비밀번호 입력 실패 횟수
    /// </summary>
    public int FailedUnlockAttempts { get; set; }

    /// <summary>
    /// 긴급 해제 사용 여부
    /// </summary>
    public bool EmergencyUnlockUsed { get; set; }

    /// <summary>
    /// 타이머 완료 여부
    /// </summary>
    public bool Completed { get; set; }

    /// <summary>
    /// 메모
    /// </summary>
    public string? Notes { get; set; }
}
