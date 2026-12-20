// 서비스 <-> 잠금화면/설정 프로그램 간 명명된 파이프 통신
//
// 요청/응답 모두 탭으로 구분한 필드 목록 (serialize.h의 JoinFields/SplitFields).
// 응답의 첫 필드는 "OK" 또는 "ERR".
//
// 명령 목록 (T = AUTH로 받은 토큰, 10분 유효)
//   STATUS <잠금화면표시중 0/1>       -> 호출자 계정의 상태
//   AUTH PW <암호> | AUTH RECOVERY <코드> | AUTH ADMIN <계정> <암호>
//                                      -> OK <토큰> | ERR <메시지> <남은시도>
//   OTP <6자리>                        -> 호출자 계정을 OTP 연장 시간만큼 연장
//   LOCKSELF                           -> 호출자 계정 지금 잠금
//   EXTEND T <계정> <분>               -> 분>0: 연장, -1: 오늘 제한 해제, 0: 연장 취소
//   LOCKUSER T <계정>                  -> 지정 계정 지금 잠금
//   GETCFG T                           -> OK <설정(INI, 비밀 제외)>
//   SETUSER T <계정> <정책(INI)>       -> 자녀 계정 추가/정책 변경
//   DELUSER T <계정>
//   RESETTODAY T <계정>
//   SETGLOBAL T <OTP연장분> <오류시동작 0/1> <작업관리자차단 0/1>
//   SETPW T <새 암호>
//   NEWRECOVERY T                      -> OK <새 복구 코드>
//   TOTPBEGIN T                        -> OK <Base32 비밀키> <otpauth URI>
//   TOTPCONFIRM T <6자리>
//   TOTPOFF T
//   LISTACCOUNTS T                     -> OK <이름> <관리자0/1> ...
//   SETUP <암호>                       -> (최초 1회, 관리자 권한 프로세스만) OK <복구 코드>
#pragma once
#include <string>
#include <vector>

namespace gt {

// 성공하면 reply[0]은 "OK" 또는 "ERR". 서비스에 연결하지 못하면 false.
bool PipeRequest(const std::vector<std::wstring>& request, std::vector<std::wstring>& reply, unsigned timeoutMs = 5000);

}  // namespace gt
