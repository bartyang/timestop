# GameTimer Pro - 작업 진행 현황

**마지막 업데이트**: 2026-12-20

---

## v2.0 네이티브 (Win32 C++) — 2026-12-20 ✅

방향 전환: 용량(72MB → 약 300KB)과 "자녀가 해제할 수 없는 구조"를 위해 Win32 C++ + SYSTEM 서비스로 재구현. 설계: `docs/아키텍처설계_v2.0.md`

- [x] SYSTEM 서비스: 사용량 집계, 정책 판정, 에이전트 재실행, 잠금 미확인 시 로그오프 (`native/src/service.cpp`)
- [x] 자녀 세션 에이전트: 트레이, 마감 전 토스트 알림, 전체 화면 다중 모니터 잠금, 단축키 차단 (`native/src/agent.cpp`)
- [x] 부모 설정: 계정별 평일/주말 한도, 사용 가능 시간대, 알림 시점, 잠금 메시지, 사용 기록, 연장/해제/지금 잠금 (`native/src/ui.cpp`)
- [x] 암호 5회 오류 시 PC 강제 종료(또는 로그오프), 재부팅 후에도 카운터 유지
- [x] 암호 복구: 복구 코드, Windows 관리자 계정 인증
- [x] 모바일 연동 1단계: TOTP(인증 앱) QR 등록, 잠금 화면 6자리 코드로 연장
- [x] 우회 차단: 설정 파일 ACL, 작업 관리자 정책, 시간대 변경 권한 제거, 안전 모드 서비스 등록
- [x] 설치/제거(`/install`, `/uninstall`), 시작 메뉴 바로 가기, 업데이트 덮어쓰기
- [x] 브랜딩 분리 (`native/src/branding.h`)
- [x] 핵심 로직 단위 테스트 75개 (`make -C native test`), 암호/OTP 테스트 (`test_crypto.cpp`, CI)
- [x] GitHub Actions: Linux 테스트, MinGW/MSVC 빌드 (`.github/workflows/native.yml`)

### v2.0 남은 작업
- [ ] 실제 Windows 10/11 PC(VM)에서 수동 시험: 설치 프로그램으로 설치, 잠금, 다중 모니터, 고DPI, 5회 오류 종료(DRYRUN 빌드), 업데이트 설치, 설정 > 앱에서 제거
- [x] CI 결과 확인: Linux 테스트 75개, Windows 암호/OTP 31개, MinGW·MSVC 빌드 모두 통과
- [ ] 모바일 연동 2단계: 텔레그램 봇 알림 + 원격 연장 (설계 5장 B안)
- [x] 설치 프로그램(Inno Setup)과 '프로그램 제거' 등록 (`native/installer/`, CI에서 설치 파일 생성) — 실제 PC 설치·제거 시험은 위 수동 시험에 포함
- [ ] 코드 서명 인증서 준비 (외부 배포 전 필수)
- [ ] 개인정보 처리 안내문 (모바일 2단계 도입 시)
- [ ] 주간 사용 통계 화면, 기록 CSV 내보내기
- [ ] 다국어(영어) 리소스 분리

---

## 완료된 작업 ✅ (v1.x WPF)

### 프로젝트 관리 및 문서화
- [x] todo.md 파일 생성 및 작업 현황 정리
- [x] CLAUDE.md에 작업 관리 워크플로우 섹션 추가
- [x] CLAUDE.md에 문서화 규칙 및 타임스탬프 규칙 추가
- [x] CLAUDE.md에 .claude/agents 활용 가이드 추가
- [x] .claude/agents 디렉토리 구조 생성 (5개 카테고리)
- [x] 우선순위 높은 에이전트 3개 구현:
  - todo-updater.md (프로젝트 관리)
  - wpf-window.md (코드 생성)
  - unit-test.md (테스팅)

### Phase 1: 기본 기능
- [x] Visual Studio 프로젝트 생성 (WPF .NET 6.0)
- [x] MVVM 프레임워크 설정 (CommunityToolkit.Mvvm NuGet)
- [x] TimerManager 구현 (`GameTimerPro/Services/TimerManager.cs`)
- [x] MainWindow UI 디자인 (`GameTimerPro/MainWindow.xaml`)
- [x] MainViewModel 구현 (`GameTimerPro/ViewModels/MainViewModel.cs`)
- [x] PasswordManager 구현 (`GameTimerPro/Services/PasswordManager.cs`)
- [x] 비밀번호 설정 UI (`GameTimerPro/Views/PasswordSetupDialog.xaml`)
- [x] 비밀번호 입력 대화상자 (`GameTimerPro/Views/PasswordDialog.xaml`)
- [x] SettingsRepository 구현 (`GameTimerPro/Data/SettingsRepository.cs`)
- [x] UserSettings 모델 (`GameTimerPro/Models/UserSettings.cs`)
- [x] UsageLog 모델 (`GameTimerPro/Models/UsageLog.cs`)

### Phase 2: 잠금 기능
- [x] KeyboardHook 구현 (`GameTimerPro/Helpers/KeyboardHook.cs`)
- [x] MouseHook 구현 (`GameTimerPro/Helpers/MouseHook.cs`)
- [x] LockScreen UI 디자인 (`GameTimerPro/Views/LockScreen.xaml`)
- [x] LockManager 구현 (`GameTimerPro/Services/LockManager.cs`)

### Phase 3: 고급 기능
- [x] NotificationManager 구현 (`GameTimerPro/Services/NotificationManager.cs`)
- [x] StartupManager 구현 (`GameTimerPro/Helpers/StartupManager.cs`)

### 기타 완료 항목
- [x] InverseBooleanConverter 헬퍼 구현 (`GameTimerPro/Helpers/InverseBooleanConverter.cs`)
- [x] AboutWindow 구현 (`GameTimerPro/Views/AboutWindow.xaml`)
- [x] SettingsWindow 구현 (`GameTimerPro/Views/SettingsWindow.xaml`)
- [x] 프로젝트 아이콘 설정 (`icon.ico`)
- [x] 개발 명세서 작성 (`개발명세서.md`)
- [x] Git 저장소 초기화

---

## 진행 중인 작업 🔄

현재 진행 중인 작업이 없습니다.

---

## 남은 작업 📋

### Phase 1 완료 항목
- [ ] 타이머 시작/중지 기능 완전 통합 테스트
- [ ] 설정 저장/로드 전체 기능 테스트

### Phase 2 완료 항목
- [ ] 비밀번호 검증 및 잠금 해제 통합 테스트
- [ ] 전체 화면 잠금 기능 테스트
- [ ] 다중 모니터 지원 테스트
- [ ] 훅 안정성 테스트
- [ ] 관리자 권한 없이 훅 동작 문제 해결

### Phase 3 남은 기능
- [ ] 10분/5분 전 알림 통합 및 테스트
- [ ] TrayIconManager 구현 (시스템 트레이)
- [ ] 시스템 트레이 컨텍스트 메뉴 구현
- [ ] 시스템 트레이 아이콘 동적 업데이트
- [ ] 자동 시작 기능 UI 통합
- [ ] LogManager 구현 (사용 로그)
- [ ] 사용 통계 UI 구현
- [ ] 사용 로그 내보내기 기능

### Phase 4: 테스트 및 배포
- [ ] 전체 기능 통합 테스트
- [ ] 메모리 누수 검사
- [ ] 예외 처리 강화
- [ ] 에러 로깅 시스템 구현
- [ ] 코드 서명 인증서 준비
- [ ] WiX 또는 Inno Setup으로 인스톨러 제작
- [ ] 사용자 매뉴얼 작성 (.md 형식)
- [ ] README.md 작성
- [ ] 릴리스 빌드 생성
- [ ] GitHub Releases 배포

### 보안 강화
- [ ] 작업 관리자 감지 및 대응 구현
- [ ] 시스템 시간 변경 감지 구현
- [ ] 긴급 해제 모드 구현
- [ ] SecureString을 사용한 비밀번호 처리 개선
- [ ] 프로세스 종료 방지 메커니즘

### UI/UX 개선
- [ ] 타이머 일시정지 비밀번호 확인 구현
- [ ] 커스텀 타이머 시간 입력 기능
- [ ] 다크 모드 지원
- [ ] 애니메이션 효과 추가
- [ ] 소리/알림 커스터마이징 옵션
- [ ] 다국어 지원 (영어, 한국어)

### 추가 기능 아이디어
- [ ] 일일/주간/월간 사용 통계 그래프
- [ ] 목표 설정 및 달성률 표시
- [ ] 휴식 시간 타이머 (포모도로 기법)
- [ ] 특정 앱/프로세스만 제한하는 모드
- [ ] 클라우드 동기화 (선택적)

### .claude/agents 개발
- [x] 디렉토리 구조 생성 (5개 카테고리)
- [x] 우선순위 높음: todo-updater.md
- [x] 우선순위 높음: wpf-window.md
- [x] 우선순위 높음: unit-test.md
- [ ] 우선순위 중간: release-notes.md
- [ ] 우선순위 중간: code-cleanup.md
- [ ] 우선순위 중간: dependency-checker.md
- [ ] 우선순위 낮음: performance-profiler.md
- [ ] 우선순위 낮음: security-scanner.md
- [ ] 우선순위 낮음: i18n-generator.md

---

## 알려진 문제 ⚠️

### 우선순위 높음
- [ ] 관리자 권한 없이 실행 시 키보드/마우스 훅이 제대로 작동하지 않을 수 있음
- [ ] 다중 모니터 환경에서 잠금 화면이 모든 모니터를 커버하지 못할 가능성

### 우선순위 중간
- [ ] 백신 프로그램에서 오진 가능성 (코드 서명 필요)
- [ ] 시스템 시간 변경으로 타이머 우회 가능

### 우선순위 낮음
- [ ] 일부 특수 키보드 단축키 차단 누락 가능성

---

## 다음 마일스톤

### 단기 목표 (1주일 이내)
1. TrayIconManager 구현 완료
2. 시스템 트레이 통합
3. LogManager 구현
4. 전체 기능 통합 테스트

### 중기 목표 (2-3주)
1. 보안 기능 강화
2. UI/UX 개선
3. 메모리 최적화
4. 단위 테스트 작성

### 장기 목표 (1-2개월)
1. 베타 테스트 진행
2. 사용자 피드백 수집
3. 인스톨러 제작
4. 공식 릴리스

---

## 작업 히스토리

### 2025-10-21
- 프로젝트 관리 시스템 구축 완료
  - todo.md 생성 및 작업 현황 체계화
  - CLAUDE.md에 작업 관리 워크플로우 추가
  - 문서화 규칙 및 타임스탬프 네이밍 컨벤션 정립
- .claude/agents 시스템 구축
  - 5개 카테고리 디렉토리 생성 (code-generator, documentation, testing, refactoring, project-management)
  - 우선순위 높은 에이전트 3개 구현:
    - todo-updater.md: todo.md 자동 업데이트 에이전트
    - wpf-window.md: WPF Window/ViewModel 자동 생성 에이전트
    - unit-test.md: xUnit 단위 테스트 자동 생성 에이전트
  - CLAUDE.md에 에이전트 활용 가이드 추가 (사용 방법, 예시, 개발 우선순위)
- Git 커밋 메시지 규칙 및 브랜치 전략 문서화

### 2025-10-14
- 프로젝트 시작
- Git 저장소 초기화
- 개발 가이드 문서 작성 (CLAUDE.md)
- 핵심 기능 대부분 구현 완료

---

## 참고사항

- 모든 작업 완료 시 이 파일을 업데이트해야 합니다
- 새로운 이슈 발견 시 "알려진 문제" 섹션에 추가
- 주요 마일스톤 달성 시 날짜와 함께 히스토리에 기록
