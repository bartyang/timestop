using System;
using System.IO;
using System.Text.Json;
using GameTimerPro.Models;

namespace GameTimerPro.Data;

public class SettingsRepository
{
    private static readonly string AppDataPath = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        "GameTimerPro"
    );

    private static readonly string SettingsPath = Path.Combine(AppDataPath, "settings.json");

    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = true,
        PropertyNameCaseInsensitive = true
    };

    /// <summary>
    /// 설정을 파일에 저장합니다.
    /// </summary>
    public void SaveSettings(UserSettings settings)
    {
        try
        {
            // 디렉토리가 없으면 생성
            Directory.CreateDirectory(AppDataPath);

            var json = JsonSerializer.Serialize(settings, JsonOptions);
            File.WriteAllText(SettingsPath, json);
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException($"Failed to save settings: {ex.Message}", ex);
        }
    }

    /// <summary>
    /// 파일에서 설정을 로드합니다.
    /// </summary>
    public UserSettings LoadSettings()
    {
        try
        {
            if (!File.Exists(SettingsPath))
            {
                // 설정 파일이 없으면 기본 설정 반환 및 저장
                var defaultSettings = new UserSettings();
                SaveSettings(defaultSettings);
                return defaultSettings;
            }

            var json = File.ReadAllText(SettingsPath);
            var settings = JsonSerializer.Deserialize<UserSettings>(json, JsonOptions);

            return settings ?? new UserSettings();
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException($"Failed to load settings: {ex.Message}", ex);
        }
    }

    /// <summary>
    /// 설정을 초기화합니다.
    /// </summary>
    public void ResetSettings()
    {
        var defaultSettings = new UserSettings();
        SaveSettings(defaultSettings);
    }

    /// <summary>
    /// 설정 파일이 존재하는지 확인합니다.
    /// </summary>
    public bool SettingsExists()
    {
        return File.Exists(SettingsPath);
    }

    /// <summary>
    /// 설정 파일을 백업합니다.
    /// </summary>
    public void BackupSettings()
    {
        if (!File.Exists(SettingsPath))
            return;

        var backupPath = Path.Combine(AppDataPath, $"settings.backup.{DateTime.Now:yyyyMMddHHmmss}.json");
        File.Copy(SettingsPath, backupPath, true);
    }
}
