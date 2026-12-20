// 설정 파일(INI 형식) 직렬화와 파이프 메시지 인코딩 (Windows API 비의존)
#pragma once
#include <string>
#include <vector>

#include "policy.h"

namespace gt {

// 줄바꿈/탭/역슬래시를 이스케이프해 한 줄 값으로 만든다
std::wstring Escape(const std::wstring& s);
std::wstring Unescape(const std::wstring& s);

// 파이프 메시지: 필드를 탭으로 연결 (각 필드는 Escape)
std::wstring JoinFields(const std::vector<std::wstring>& fields);
std::vector<std::wstring> SplitFields(const std::wstring& msg);

// includeSecrets=false 이면 암호 해시/OTP 비밀키를 빼고 내보낸다 (설정 화면 전달용)
std::wstring SerializeConfig(const GlobalConfig& cfg, bool includeSecrets);
bool ParseConfig(const std::wstring& text, GlobalConfig& cfg);

// 사용자 1명의 정책만 (설정 화면 -> 서비스)
std::wstring SerializePolicy(const UserPolicy& p);
bool ParsePolicy(const std::wstring& text, UserPolicy& p);

std::wstring JoinInts(const std::vector<int>& v);
std::vector<int> ParseIntList(const std::wstring& s);
long long ToInt(const std::wstring& s, long long def = 0);

}  // namespace gt
