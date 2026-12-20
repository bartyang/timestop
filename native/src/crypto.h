// Windows CNG(BCrypt) 기반 암호 기능 - 외부 라이브러리 없음
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gt {

std::vector<uint8_t> RandomBytes(size_t n);
uint32_t RandomUniform(uint32_t bound);

std::wstring ToHex(const std::vector<uint8_t>& data);
std::vector<uint8_t> FromHex(const std::wstring& hex);

// 암호 해시: "pbkdf2-sha256$반복$salt(hex)$hash(hex)"
std::wstring HashSecret(const std::wstring& secret);
bool VerifySecret(const std::wstring& secret, const std::wstring& stored);

// 복구 코드 "XXXXX-XXXXX-XXXXX-XXXXX" (혼동 문자 제외)
std::wstring GenerateRecoveryCode();
std::wstring NormalizeRecoveryCode(const std::wstring& input);

// TOTP (RFC 6238: HMAC-SHA1, 6자리, 30초)
std::vector<uint8_t> HmacSha1(const std::vector<uint8_t>& key, const std::vector<uint8_t>& msg);
std::wstring TotpCode(const std::vector<uint8_t>& secret, int64_t step);
// 일치한 time-step 반환, 실패 시 -1. lastUsedStep 이하는 재사용으로 거부. 앞뒤 1스텝 허용.
int64_t TotpVerify(const std::vector<uint8_t>& secret, const std::wstring& code, int64_t unixNow, int64_t lastUsedStep);

std::wstring Base32Encode(const std::vector<uint8_t>& data);
std::vector<uint8_t> Base32Decode(const std::wstring& text);

}  // namespace gt
