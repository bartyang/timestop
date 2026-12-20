// 암호/OTP 테스트 (Windows 실행파일. Linux에서는 make test-win 후 wine으로 실행)
#include <windows.h>

#include <cstdio>

#include "../src/crypto.h"

using namespace gt;

static int g_fail = 0, g_pass = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (cond) {                                                     \
            g_pass++;                                                   \
        } else {                                                        \
            g_fail++;                                                   \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                               \
    } while (0)

int wmain() {
    // RFC 6238 부록 B (SHA1) 시험 벡터 - 8자리 값의 마지막 6자리
    std::vector<uint8_t> secret;
    for (char c : std::string("12345678901234567890")) secret.push_back((uint8_t)c);
    CHECK(TotpCode(secret, 59 / 30) == L"287082");
    CHECK(TotpCode(secret, 1111111109 / 30) == L"081804");
    CHECK(TotpCode(secret, 1111111111 / 30) == L"050471");
    CHECK(TotpCode(secret, 1234567890 / 30) == L"005924");
    CHECK(TotpCode(secret, 2000000000 / 30) == L"279037");

    // 검증: ±1 스텝 허용, 재사용 거부
    int64_t now = 1234567890;
    int64_t step = now / 30;
    CHECK(TotpVerify(secret, L"005924", now, 0) == step);
    CHECK(TotpVerify(secret, TotpCode(secret, step - 1), now, 0) == step - 1);
    CHECK(TotpVerify(secret, TotpCode(secret, step + 1), now, 0) == step + 1);
    CHECK(TotpVerify(secret, TotpCode(secret, step - 2), now, 0) == -1);
    CHECK(TotpVerify(secret, L"005924", now, step) == -1);  // 이미 사용
    CHECK(TotpVerify(secret, L"005 924", now, 0) == step);  // 공백 허용
    CHECK(TotpVerify(secret, L"12345", now, 0) == -1);

    // Base32 (RFC 4648)
    std::vector<uint8_t> foobar{'f', 'o', 'o', 'b', 'a', 'r'};
    CHECK(Base32Encode(foobar) == L"MZXW6YTBOI");
    CHECK(Base32Decode(L"MZXW6YTBOI") == foobar);
    CHECK(Base32Decode(L"mzxw 6ytb-oi") == foobar);
    auto rnd = RandomBytes(20);
    CHECK(Base32Decode(Base32Encode(rnd)) == rnd);
    CHECK(Base32Encode(rnd).size() == 32);

    // PBKDF2 암호 해시
    std::wstring h = HashSecret(L"부모암호1234");
    CHECK(h.rfind(L"pbkdf2-sha256$120000$", 0) == 0);
    CHECK(VerifySecret(L"부모암호1234", h));
    CHECK(!VerifySecret(L"부모암호1235", h));
    CHECK(!VerifySecret(L"", h));
    CHECK(HashSecret(L"same") != HashSecret(L"same"));  // salt
    CHECK(!VerifySecret(L"x", L"garbage"));
    CHECK(!VerifySecret(L"x", L"pbkdf2-sha256$0$aa$bb"));

    // 복구 코드
    std::wstring code = GenerateRecoveryCode();
    CHECK(code.size() == 23 && code[5] == L'-' && code[11] == L'-' && code[17] == L'-');
    CHECK(code.find_first_of(L"01OIL") == std::wstring::npos);
    std::wstring norm = NormalizeRecoveryCode(code);
    CHECK(norm.size() == 20);
    std::wstring lower;
    for (wchar_t c : code) lower += (wchar_t)towlower(c);
    CHECK(NormalizeRecoveryCode(L" " + lower + L" ") == norm);
    std::wstring rh = HashSecret(norm);
    CHECK(VerifySecret(NormalizeRecoveryCode(lower), rh));

    CHECK(FromHex(ToHex(rnd)) == rnd);
    CHECK(FromHex(L"zz").empty());

    std::printf("crypto tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
