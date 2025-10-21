using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Windows.Media.Imaging;

namespace GameTimerPro.Helpers;

/// <summary>
/// 동적으로 아이콘을 생성하는 헬퍼 클래스
/// 타이머 시간을 아이콘에 그려서 작업 표시줄에 표시합니다.
/// </summary>
public static class IconHelper
{
    /// <summary>
    /// 시간을 아이콘에 그려서 생성합니다.
    /// </summary>
    /// <param name="timeSpan">표시할 시간</param>
    /// <param name="isRunning">타이머 실행 중 여부</param>
    /// <returns>생성된 아이콘</returns>
    public static Icon CreateTimeIcon(TimeSpan timeSpan, bool isRunning = true)
    {
        // 아이콘 크기 (32x32 권장)
        int iconSize = 32;

        using (Bitmap bitmap = new Bitmap(iconSize, iconSize))
        using (Graphics graphics = Graphics.FromImage(bitmap))
        {
            // 고품질 렌더링 설정
            graphics.SmoothingMode = SmoothingMode.AntiAlias;
            graphics.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAlias;
            graphics.InterpolationMode = InterpolationMode.HighQualityBicubic;

            // 배경색 (타이머 상태에 따라 색상 변경)
            Color backgroundColor = isRunning ? Color.FromArgb(52, 152, 219) : Color.FromArgb(149, 165, 166);

            // 원형 배경 그리기
            using (SolidBrush backgroundBrush = new SolidBrush(backgroundColor))
            {
                graphics.FillEllipse(backgroundBrush, 0, 0, iconSize - 1, iconSize - 1);
            }

            // 테두리 그리기
            using (Pen borderPen = new Pen(Color.White, 2))
            {
                graphics.DrawEllipse(borderPen, 1, 1, iconSize - 3, iconSize - 3);
            }

            // 시간 텍스트 생성 (예: "1h" 또는 "30m")
            string timeText = FormatTimeForIcon(timeSpan);

            // 폰트 크기 동적 조정
            int fontSize = timeText.Length <= 2 ? 14 : (timeText.Length == 3 ? 11 : 9);
            using (Font font = new Font("Arial", fontSize, FontStyle.Bold, GraphicsUnit.Pixel))
            using (SolidBrush textBrush = new SolidBrush(Color.White))
            {
                // 텍스트 중앙 정렬
                SizeF textSize = graphics.MeasureString(timeText, font);
                float x = (iconSize - textSize.Width) / 2;
                float y = (iconSize - textSize.Height) / 2;

                graphics.DrawString(timeText, font, textBrush, x, y);
            }

            // Bitmap을 Icon으로 변환
            IntPtr hIcon = bitmap.GetHicon();
            Icon icon = Icon.FromHandle(hIcon);

            return icon;
        }
    }

    /// <summary>
    /// 기본 아이콘 생성 (시간 표시 없음)
    /// </summary>
    public static Icon CreateDefaultIcon()
    {
        int iconSize = 32;

        using (Bitmap bitmap = new Bitmap(iconSize, iconSize))
        using (Graphics graphics = Graphics.FromImage(bitmap))
        {
            graphics.SmoothingMode = SmoothingMode.AntiAlias;

            // 회색 원형 배경
            using (SolidBrush backgroundBrush = new SolidBrush(Color.FromArgb(149, 165, 166)))
            {
                graphics.FillEllipse(backgroundBrush, 0, 0, iconSize - 1, iconSize - 1);
            }

            // 테두리
            using (Pen borderPen = new Pen(Color.White, 2))
            {
                graphics.DrawEllipse(borderPen, 1, 1, iconSize - 3, iconSize - 3);
            }

            // 시계 아이콘 (간단한 시침/분침)
            using (Pen clockPen = new Pen(Color.White, 2))
            {
                // 시침
                graphics.DrawLine(clockPen, iconSize / 2, iconSize / 2, iconSize / 2, iconSize / 2 - 6);
                // 분침
                graphics.DrawLine(clockPen, iconSize / 2, iconSize / 2, iconSize / 2 + 5, iconSize / 2);
            }

            IntPtr hIcon = bitmap.GetHicon();
            Icon icon = Icon.FromHandle(hIcon);

            return icon;
        }
    }

    /// <summary>
    /// 시간을 아이콘에 표시하기 적합한 짧은 형식으로 변환
    /// </summary>
    private static string FormatTimeForIcon(TimeSpan timeSpan)
    {
        int totalMinutes = (int)timeSpan.TotalMinutes;
        int hours = timeSpan.Hours;
        int minutes = timeSpan.Minutes;

        // 1시간 이상: "Xh" 형식
        if (totalMinutes >= 60)
        {
            return $"{hours}h";
        }
        // 10분 이상: "XXm" 형식
        else if (totalMinutes >= 10)
        {
            return $"{totalMinutes}m";
        }
        // 1분 이상: "Xm" 형식
        else if (totalMinutes >= 1)
        {
            return $"{totalMinutes}m";
        }
        // 1분 미만: "XXs" 형식
        else
        {
            return $"{timeSpan.Seconds}s";
        }
    }

    /// <summary>
    /// Icon을 BitmapSource로 변환 (WPF용)
    /// </summary>
    public static BitmapSource ConvertIconToBitmapSource(Icon icon)
    {
        using (Bitmap bitmap = icon.ToBitmap())
        {
            IntPtr hBitmap = bitmap.GetHbitmap();

            try
            {
                return System.Windows.Interop.Imaging.CreateBitmapSourceFromHBitmap(
                    hBitmap,
                    IntPtr.Zero,
                    System.Windows.Int32Rect.Empty,
                    BitmapSizeOptions.FromEmptyOptions());
            }
            finally
            {
                // 네이티브 메모리 해제
                DeleteObject(hBitmap);
            }
        }
    }

    [System.Runtime.InteropServices.DllImport("gdi32.dll", SetLastError = true)]
    private static extern bool DeleteObject(IntPtr hObject);
}
