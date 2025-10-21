# WPF Window Generator Agent

## 목적
MVVM 패턴을 준수하는 WPF Window와 ViewModel을 일관된 스타일로 자동 생성합니다.

## 입력 매개변수
- `window_name`: Window 클래스 이름 (예: "UsageStatisticsWindow")
- `title`: Window 제목 (예: "사용 통계")
- `width`: Window 너비 (기본값: 600)
- `height`: Window 높이 (기본값: 450)
- `has_viewmodel`: ViewModel 생성 여부 (기본값: true)
- `has_buttons`: 하단 버튼 영역 포함 여부 (기본값: true)
- `style`: UI 스타일 (basic/modern/minimal, 기본값: basic)

## 실행 단계

### 1. 파일 경로 결정
```
XAML 파일: GameTimerPro/Views/{window_name}.xaml
C# 파일: GameTimerPro/Views/{window_name}.xaml.cs
ViewModel: GameTimerPro/ViewModels/{window_name}ViewModel.cs
```

### 2. XAML 파일 생성
```xml
<Window x:Class="GameTimerPro.Views.{window_name}"
        xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        xmlns:vm="clr-namespace:GameTimerPro.ViewModels"
        Title="{title}"
        Height="{height}"
        Width="{width}"
        WindowStartupLocation="CenterScreen"
        ResizeMode="CanResize">

    <Window.DataContext>
        <vm:{window_name}ViewModel/>
    </Window.DataContext>

    <Grid Margin="20">
        <Grid.RowDefinitions>
            <RowDefinition Height="*"/>
            <RowDefinition Height="Auto"/>
        </Grid.RowDefinitions>

        <!-- 메인 컨텐츠 영역 -->
        <Border Grid.Row="0"
                BorderBrush="#CCCCCC"
                BorderThickness="1"
                Padding="10">
            <StackPanel>
                <TextBlock Text="컨텐츠 영역"
                           FontSize="16"
                           HorizontalAlignment="Center"/>
                <!-- 여기에 UI 요소 추가 -->
            </StackPanel>
        </Border>

        <!-- 버튼 영역 -->
        <StackPanel Grid.Row="1"
                    Orientation="Horizontal"
                    HorizontalAlignment="Right"
                    Margin="0,10,0,0">
            <Button Content="확인"
                    Width="80"
                    Height="30"
                    Margin="5,0"
                    Command="{Binding OkCommand}"/>
            <Button Content="취소"
                    Width="80"
                    Height="30"
                    Margin="5,0"
                    Click="CancelButton_Click"/>
        </StackPanel>
    </Grid>
</Window>
```

### 3. Code-behind 파일 생성
```csharp
using System.Windows;

namespace GameTimerPro.Views
{
    /// <summary>
    /// {window_name}.xaml에 대한 상호 작용 논리
    /// </summary>
    public partial class {window_name} : Window
    {
        public {window_name}()
        {
            InitializeComponent();
        }

        private void CancelButton_Click(object sender, RoutedEventArgs e)
        {
            this.Close();
        }
    }
}
```

### 4. ViewModel 파일 생성 (has_viewmodel=true인 경우)
```csharp
using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Windows.Input;
using CommunityToolkit.Mvvm.Input;

namespace GameTimerPro.ViewModels
{
    /// <summary>
    /// {window_name}의 ViewModel
    /// </summary>
    public class {window_name}ViewModel : INotifyPropertyChanged
    {
        public event PropertyChangedEventHandler PropertyChanged;

        // Commands
        public ICommand OkCommand { get; }

        public {window_name}ViewModel()
        {
            OkCommand = new RelayCommand(ExecuteOk);
        }

        private void ExecuteOk()
        {
            // OK 버튼 로직
        }

        protected void OnPropertyChanged([CallerMemberName] string propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }
    }
}
```

### 5. 프로젝트 파일 업데이트
```
- .csproj 파일에 새 파일들 포함 확인
- 빌드가 정상적으로 되는지 확인
```

### 6. todo.md 업데이트
```
- 완료된 작업 섹션에 추가
- 관련 체크리스트 항목 체크
```

## 출력 형식

### 생성되는 파일 목록
```
✓ GameTimerPro/Views/{window_name}.xaml
✓ GameTimerPro/Views/{window_name}.xaml.cs
✓ GameTimerPro/ViewModels/{window_name}ViewModel.cs (선택적)
```

### 콘솔 출력
```
[WPF Window Generator]
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
생성 완료: {window_name}

파일:
  ✓ Views/{window_name}.xaml
  ✓ Views/{window_name}.xaml.cs
  ✓ ViewModels/{window_name}ViewModel.cs

다음 단계:
  1. XAML 파일에 UI 요소 추가
  2. ViewModel에 비즈니스 로직 구현
  3. 필요한 경우 서비스 의존성 주입
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
```

## 사용 예시

### 예시 1: 기본 Window 생성
```
사용자: "@.claude/agents/code-generator/wpf-window.md를 사용하여
UsageStatisticsWindow를 생성해줘"

에이전트 실행:
- window_name: UsageStatisticsWindow
- title: 사용 통계
- 기본 크기 사용 (600x450)
- ViewModel 포함
- 하단 버튼 포함

결과:
✓ 3개 파일 생성
✓ MVVM 패턴 적용
✓ todo.md 업데이트
```

### 예시 2: 커스텀 설정으로 생성
```
사용자: "AboutWindow를 만들되, 크기는 400x300으로 하고
버튼은 '닫기' 하나만 있으면 돼"

에이전트 실행:
- window_name: AboutWindow
- title: About GameTimer Pro
- width: 400, height: 300
- has_viewmodel: false (단순 정보 표시용)
- 커스텀 버튼 레이아웃
```

### 예시 3: 다이얼로그 스타일
```
사용자: "비밀번호 변경 다이얼로그를 만들어줘"

에이전트 실행:
- window_name: PasswordChangeDialog
- WindowStyle="ThreeDBorderWindow"
- ResizeMode="NoResize"
- ShowInTaskbar="False"
- Owner 설정 자동 추가
```

## 스타일 템플릿

### Basic Style (기본)
```xml
- 단순한 Grid 레이아웃
- 흰색 배경
- 표준 버튼 스타일
- 최소한의 마진/패딩
```

### Modern Style
```xml
- Rounded corners (CornerRadius="5")
- Shadow effects
- Gradient backgrounds
- Material Design 영감
- 애니메이션 효과
```

### Minimal Style
```xml
- Flat design
- 단색 배경
- 얇은 테두리
- 간결한 레이아웃
```

## 의존성
- .NET 6.0+
- WPF
- CommunityToolkit.Mvvm (ViewModel 생성 시)
- System.Windows.Input

## 주의사항

### 네이밍 규칙
1. **Window 이름**: PascalCase, "Window" 접미사 (예: SettingsWindow)
2. **ViewModel 이름**: {WindowName}ViewModel
3. **네임스페이스**: GameTimerPro.Views / GameTimerPro.ViewModels

### 자동 추가되는 기능
```
✓ INotifyPropertyChanged 구현
✓ RelayCommand 사용 (CommunityToolkit.Mvvm)
✓ OnPropertyChanged 헬퍼 메서드
✓ XML 문서화 주석
✓ using 문 정리
```

### 빌드 전 확인사항
```
1. [ ] 파일 이름 중복 확인
2. [ ] 네임스페이스 일관성 확인
3. [ ] NuGet 패키지 설치 확인 (CommunityToolkit.Mvvm)
4. [ ] .csproj 파일에 새 파일 포함 확인
```

## 고급 기능

### 1. 데이터 바인딩 템플릿 추가
```
사용자 요청 시 자동으로 추가:
- ListBox/DataGrid 바인딩
- ComboBox 아이템 소스
- TextBox 양방향 바인딩
- Validation 규칙
```

### 2. 커스텀 컨트롤 통합
```
- UserControl 임베딩
- 커스텀 헤더/푸터
- 재사용 가능한 컴포넌트
```

### 3. 리소스 딕셔너리 연결
```xml
<Window.Resources>
    <ResourceDictionary>
        <ResourceDictionary.MergedDictionaries>
            <ResourceDictionary Source="/Resources/Styles/Common.xaml"/>
        </ResourceDictionary.MergedDictionaries>
    </ResourceDictionary>
</Window.Resources>
```

## 향후 개선사항
1. Live Preview (디자이너 미리보기)
2. 반응형 레이아웃 자동 생성
3. 다국어 리소스 자동 연결
4. 접근성 (Accessibility) 기본 설정
5. 단위 테스트 스텁 자동 생성
