; 설치 프로그램 (Inno Setup 6.3 이상)
;
;   빌드:  build\GameTimer.exe를 먼저 만든 뒤
;          iscc installer\GameTimer.iss            (또는 build_setup.bat)
;   결과:  build\GameTimerPro-Setup-<버전>.exe
;
; 실제 설치(서비스 등록, 파일 복사, 보호 폴더, '프로그램 제거' 등록, 부모 암호 설정)는
; GameTimer.exe /install /setup 이 한다. 이 설치 프로그램은 안내 마법사와 실행파일 전달만 맡는다.
;   - 실행 중인 서비스·자녀 세션 에이전트의 파일 교체(업데이트)를 exe가 이미 처리하므로
;     Inno Setup이 Program Files에 직접 파일을 쓰지 않는다(재부팅 요구 방지).
;   - 제거는 exe가 등록한 '프로그램 제거' 항목("GameTimer.exe" /uninstall)이 맡는다.
;     Inno 제거 프로그램을 쓰면 부모 암호 확인 전에 제거 확인 창이 먼저 떠서 흐름이 어긋난다.
; 제품명·버전·배포처는 native/src/branding.h → exe 버전 정보에서 읽는다(여기에 쓰지 않는다).

#if Ver < EncodeVer(6, 3, 0)
  #error Inno Setup 6.3 이상이 필요합니다.
#endif

#ifndef SourceExe
  #define SourceExe AddBackslash(SourcePath) + "..\build\GameTimer.exe"
#endif
#if !FileExists(SourceExe)
  #error build\GameTimer.exe가 없습니다. 먼저 실행파일을 빌드하세요.
#endif

#define AppName      GetStringFileInfo(SourceExe, "ProductName")
#define AppVersion   GetStringFileInfo(SourceExe, "ProductVersion")
#define AppPublisher GetStringFileInfo(SourceExe, "CompanyName")
#if AppName == "" || AppVersion == ""
  #error 실행파일의 버전 정보(ProductName, ProductVersion)를 읽지 못했습니다.
#endif

[Setup]
AppId=GameTimerPro
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
VersionInfoVersion={#AppVersion}
VersionInfoProductName={#AppName}
VersionInfoDescription={#AppName} 설치 프로그램
; 파일은 exe가 %ProgramFiles%\GameTimerPro에 직접 설치한다.
CreateAppDir=no
Uninstallable=no
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
CloseApplications=no
RestartApplications=no
InfoBeforeFile=info_before.txt
SetupIconFile=..\res\app.ico
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
OutputDir=..\build
OutputBaseFilename=GameTimerPro-Setup-{#AppVersion}
; 코드 서명(외부 배포 전 필수): 서명 도구를 등록한 뒤 아래 주석을 풀고 exe도 같은 인증서로 서명한다.
; SignTool=signtool sign /fd sha256 /tr http://timestamp.digicert.com /td sha256 /f "$qcert.pfx$q" /p "$qpassword$q" $f

[Languages]
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"

[Messages]
ReadyLabel1=[설치]를 누르면 관리자 확인 후 사용시간 제어 서비스를 설치하고, 이어서 부모 암호와 자녀 계정을 설정합니다.
ReadyLabel2a=
FinishedHeadingLabel={#AppName} 설치를 마쳤습니다
FinishedLabelNoIcons=부모 설정은 시작 메뉴의 '{#AppName} 설정'에서 언제든 열 수 있습니다.%n%n제거: 설정 > 앱 (또는 제어판 > 프로그램 제거)에서 {#AppName}을 선택하세요. 제거하려면 부모 암호가 필요합니다.

[Files]
; 설치 폴더로 복사하지 않고, 준비 단계에서 임시 폴더로 꺼내 /install을 실행한다.
Source: "{#SourceExe}"; DestDir: "{tmp}"; Flags: dontcopy

[Code]
const
  { native/src/main.cpp 의 kExit* 값과 같게 }
  EXIT_OK = 0;
  EXIT_CANCELLED = 2;
  EXIT_NEEDS_RESTART = 3;   { 서비스는 등록됐지만 아직 시작되지 않음 }

var
  RestartAfterSetup: Boolean;

function NeedRestart(): Boolean;
begin
  Result := RestartAfterSetup;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Exe: String;
  Code: Integer;
begin
  Result := '';
  ExtractTemporaryFile('GameTimer.exe');
  Exe := ExpandConstant('{tmp}\GameTimer.exe');
  { 부모 암호 설정, 복구 코드 표시, 설정 화면이 이어서 뜬다. 모두 닫힐 때까지 기다린다. }
  if not Exec(Exe, '/install /setup', ExpandConstant('{tmp}'), SW_SHOWNORMAL, ewWaitUntilTerminated, Code) then
    Result := '설치 도구를 실행하지 못했습니다: ' + SysErrorMessage(Code)
  else if Code = EXIT_NEEDS_RESTART then
    RestartAfterSetup := True
  else if Code = EXIT_CANCELLED then
    Result := '설치가 취소되었습니다.'
  else if Code <> EXIT_OK then
    Result := '설치 중 오류가 발생했습니다(코드 ' + IntToStr(Code) + '). 표시된 안내를 확인한 뒤 다시 시도하세요.';
end;
