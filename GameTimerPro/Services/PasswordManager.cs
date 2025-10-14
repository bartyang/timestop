using System;
using System.Security.Cryptography;

namespace GameTimerPro.Services;

public static class PasswordManager
{
    private const int SaltSize = 32;
    private const int KeySize = 32;
    private const int Iterations = 100000;

    /// <summary>
    /// 비밀번호를 PBKDF2 알고리즘으로 해싱합니다.
    /// </summary>
    /// <param name="password">원본 비밀번호</param>
    /// <returns>Base64로 인코딩된 해시 문자열</returns>
    public static string HashPassword(string password)
    {
        if (string.IsNullOrWhiteSpace(password))
            throw new ArgumentException("Password cannot be empty", nameof(password));

        // 솔트 생성
        byte[] salt = RandomNumberGenerator.GetBytes(SaltSize);

        // PBKDF2로 해싱
        byte[] hash = Rfc2898DeriveBytes.Pbkdf2(
            password,
            salt,
            Iterations,
            HashAlgorithmName.SHA256,
            KeySize
        );

        // 솔트와 해시를 결합하여 저장
        byte[] combined = new byte[SaltSize + KeySize];
        Array.Copy(salt, 0, combined, 0, SaltSize);
        Array.Copy(hash, 0, combined, SaltSize, KeySize);

        return Convert.ToBase64String(combined);
    }

    /// <summary>
    /// 입력된 비밀번호가 저장된 해시와 일치하는지 검증합니다.
    /// </summary>
    /// <param name="password">검증할 비밀번호</param>
    /// <param name="hashedPassword">저장된 해시 문자열</param>
    /// <returns>비밀번호가 일치하면 true, 그렇지 않으면 false</returns>
    public static bool VerifyPassword(string password, string hashedPassword)
    {
        if (string.IsNullOrWhiteSpace(password))
            return false;

        if (string.IsNullOrWhiteSpace(hashedPassword))
            return false;

        try
        {
            byte[] combined = Convert.FromBase64String(hashedPassword);

            if (combined.Length != SaltSize + KeySize)
                return false;

            // 솔트 추출
            byte[] salt = new byte[SaltSize];
            Array.Copy(combined, 0, salt, 0, SaltSize);

            // 저장된 해시 추출
            byte[] storedHash = new byte[KeySize];
            Array.Copy(combined, SaltSize, storedHash, 0, KeySize);

            // 입력된 비밀번호로 해시 생성
            byte[] testHash = Rfc2898DeriveBytes.Pbkdf2(
                password,
                salt,
                Iterations,
                HashAlgorithmName.SHA256,
                KeySize
            );

            // 비교 (타이밍 공격 방지)
            return CryptographicOperations.FixedTimeEquals(storedHash, testHash);
        }
        catch
        {
            return false;
        }
    }

    /// <summary>
    /// 비밀번호 강도를 검증합니다.
    /// </summary>
    /// <param name="password">검증할 비밀번호</param>
    /// <returns>강도 점수 (0-100)</returns>
    public static int GetPasswordStrength(string password)
    {
        if (string.IsNullOrWhiteSpace(password))
            return 0;

        int score = 0;

        // 길이 (최대 40점)
        score += Math.Min(password.Length * 4, 40);

        // 대문자 포함 (15점)
        if (password.Any(char.IsUpper))
            score += 15;

        // 소문자 포함 (15점)
        if (password.Any(char.IsLower))
            score += 15;

        // 숫자 포함 (15점)
        if (password.Any(char.IsDigit))
            score += 15;

        // 특수문자 포함 (15점)
        if (password.Any(c => !char.IsLetterOrDigit(c)))
            score += 15;

        return Math.Min(score, 100);
    }

    /// <summary>
    /// 비밀번호가 최소 요구사항을 만족하는지 검증합니다.
    /// </summary>
    /// <param name="password">검증할 비밀번호</param>
    /// <param name="errorMessage">오류 메시지</param>
    /// <returns>유효하면 true, 그렇지 않으면 false</returns>
    public static bool ValidatePassword(string password, out string errorMessage)
    {
        errorMessage = string.Empty;

        if (string.IsNullOrWhiteSpace(password))
        {
            errorMessage = "비밀번호를 입력해주세요.";
            return false;
        }

        if (password.Length < 4)
        {
            errorMessage = "비밀번호는 최소 4자 이상이어야 합니다.";
            return false;
        }

        if (password.Length > 50)
        {
            errorMessage = "비밀번호는 최대 50자까지 입력 가능합니다.";
            return false;
        }

        return true;
    }
}
