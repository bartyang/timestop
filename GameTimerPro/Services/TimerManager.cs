using System;
using System.Timers;

namespace GameTimerPro.Services;

public class TimerManager : IDisposable
{
    private System.Timers.Timer? _mainTimer;
    private TimeSpan _remainingTime;
    private DateTime _endTime;
    private bool _isPaused;
    private int _customAlertMinutes;

    public event EventHandler<TimeSpan>? TimeUpdated;
    public event EventHandler<int>? MinutesRemainingAlert; // 10분, 사용자 정의 분 전
    public event EventHandler? FinalAlert; // 30초 전 최종 경고
    public event EventHandler? TimeExpired;

    private bool _alert10MinShown;
    private bool _alertCustomMinShown;
    private bool _alertFinalShown;

    public TimeSpan RemainingTime => _remainingTime;
    public bool IsRunning => _mainTimer?.Enabled ?? false;
    public bool IsPaused => _isPaused;

    public void StartTimer(TimeSpan duration, int customAlertMinutes = 0)
    {
        _remainingTime = duration;
        _endTime = DateTime.Now.Add(duration);
        _isPaused = false;
        _alert10MinShown = false;
        _alertCustomMinShown = false;
        _alertFinalShown = false;
        _customAlertMinutes = customAlertMinutes;

        _mainTimer = new System.Timers.Timer(1000); // 1초마다
        _mainTimer.Elapsed += OnTimerElapsed;
        _mainTimer.Start();
    }

    private void OnTimerElapsed(object? sender, ElapsedEventArgs e)
    {
        _remainingTime = _endTime - DateTime.Now;

        if (_remainingTime.TotalSeconds <= 0)
        {
            _mainTimer?.Stop();
            _remainingTime = TimeSpan.Zero;
            TimeExpired?.Invoke(this, EventArgs.Empty);
            return;
        }

        TimeUpdated?.Invoke(this, _remainingTime);

        // 알림 체크 (각 알림은 한 번만 발생)
        if (!_alert10MinShown && _remainingTime.TotalMinutes <= 10 && _remainingTime.TotalMinutes > 9.98)
        {
            _alert10MinShown = true;
            MinutesRemainingAlert?.Invoke(this, 10);
        }
        else if (_customAlertMinutes > 0 && !_alertCustomMinShown &&
                 _remainingTime.TotalMinutes <= _customAlertMinutes &&
                 _remainingTime.TotalMinutes > (_customAlertMinutes - 0.02))
        {
            _alertCustomMinShown = true;
            MinutesRemainingAlert?.Invoke(this, _customAlertMinutes);
        }

        // 30초 전 최종 경고
        if (!_alertFinalShown && _remainingTime.TotalSeconds <= 30 && _remainingTime.TotalSeconds > 29)
        {
            _alertFinalShown = true;
            FinalAlert?.Invoke(this, EventArgs.Empty);
        }
    }

    public void PauseTimer()
    {
        if (_mainTimer != null && !_isPaused)
        {
            _mainTimer.Stop();
            _isPaused = true;
        }
    }

    public void ResumeTimer()
    {
        if (_mainTimer != null && _isPaused)
        {
            _endTime = DateTime.Now.Add(_remainingTime);
            _mainTimer.Start();
            _isPaused = false;
        }
    }

    public void StopTimer()
    {
        _mainTimer?.Stop();
        _mainTimer?.Dispose();
        _mainTimer = null;
        _remainingTime = TimeSpan.Zero;
        _isPaused = false;
    }

    public void AddTime(TimeSpan additionalTime)
    {
        _endTime = _endTime.Add(additionalTime);
        _remainingTime = _endTime - DateTime.Now;
    }

    public void Dispose()
    {
        _mainTimer?.Stop();
        _mainTimer?.Dispose();
        _mainTimer = null;
    }
}
