#include "crypto.h"

#include <windows.h>
#include <bcrypt.h>

#include <cwctype>

#ifndef NT_SUCCESS
#define NT_SUCCESS(s) (((NTSTATUS)(s)) >= 0)
#endif

namespace gt {

static const int kPbkdf2Iterations = 120000;

std::vector<uint8_t> RandomBytes(size_t n) {
    std::vector<uint8_t> buf(n);
    BCryptGenRandom(nullptr, buf.data(), (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    return buf;
}

uint32_t RandomUniform(uint32_t bound) {
    if (bound == 0) return 0;
    uint32_t limit = UINT32_MAX - (UINT32_MAX % bound);
    for (;;) {
        auto b = RandomBytes(4);
        uint32_t v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
        if (v < limit) return v % bound;
    }
}

std::wstring ToHex(const std::vector<uint8_t>& data) {
    static const wchar_t* digits = L"0123456789abcdef";
    std::wstring out;
    out.reserve(data.size() * 2);
    for (uint8_t b : data) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}

std::vector<uint8_t> FromHex(const std::wstring& hex) {
    std::vector<uint8_t> out;
    if (hex.size() % 2) return out;
    auto val = [](wchar_t c) -> int {
        if (c >= L'0' && c <= L'9') return c - L'0';
        if (c >= L'a' && c <= L'f') return c - L'a' + 10;
        if (c >= L'A' && c <= L'F') return c - L'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = val(hex[i]), lo = val(hex[i + 1]);
        if (hi < 0 || lo < 0) return {};
        out.push_back((uint8_t)(hi * 16 + lo));
    }
    return out;
}

static std::string ToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

static bool Pbkdf2(const std::wstring& secret, const std::vector<uint8_t>& salt, ULONGLONG iterations,
                   std::vector<uint8_t>& out) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
        return false;
    std::string pw = ToUtf8(secret);
    NTSTATUS st = BCryptDeriveKeyPBKDF2(alg, (PUCHAR)pw.data(), (ULONG)pw.size(), (PUCHAR)salt.data(),
                                        (ULONG)salt.size(), iterations, out.data(), (ULONG)out.size(), 0);
    SecureZeroMemory(&pw[0], pw.size());
    BCryptCloseAlgorithmProvider(alg, 0);
    return NT_SUCCESS(st);
}

std::wstring HashSecret(const std::wstring& secret) {
    auto salt = RandomBytes(16);
    std::vector<uint8_t> hash(32);
    if (!Pbkdf2(secret, salt, kPbkdf2Iterations, hash)) return L"";
    return L"pbkdf2-sha256$" + std::to_wstring(kPbkdf2Iterations) + L"$" + ToHex(salt) + L"$" + ToHex(hash);
}

bool VerifySecret(const std::wstring& secret, const std::wstring& stored) {
    // pbkdf2-sha256$iter$salt$hash
    std::vector<std::wstring> parts;
    std::wstring cur;
    for (wchar_t c : stored) {
        if (c == L'$') { parts.push_back(cur); cur.clear(); }
        else cur += c;
    }
    parts.push_back(cur);
    if (parts.size() != 4 || parts[0] != L"pbkdf2-sha256") return false;
    ULONGLONG iter = _wtoi64(parts[1].c_str());
    if (iter == 0 || iter > 10000000) return false;
    auto salt = FromHex(parts[2]);
    auto expected = FromHex(parts[3]);
    if (salt.empty() || expected.empty()) return false;
    std::vector<uint8_t> actual(expected.size());
    if (!Pbkdf2(secret, salt, iter, actual)) return false;
    uint8_t diff = 0;
    for (size_t i = 0; i < actual.size(); i++) diff |= actual[i] ^ expected[i];
    return diff == 0;
}

std::wstring GenerateRecoveryCode() {
    static const wchar_t* alphabet = L"ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    const uint32_t n = 31;
    std::wstring out;
    for (int i = 0; i < 20; i++) {
        if (i > 0 && i % 5 == 0) out += L'-';
        out += alphabet[RandomUniform(n)];
    }
    return out;
}

std::wstring NormalizeRecoveryCode(const std::wstring& input) {
    std::wstring out;
    for (wchar_t c : input) {
        if ((c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z')) out += c;
        else if (c >= L'a' && c <= L'z') out += (wchar_t)(c - 32);
    }
    return out;
}

std::vector<uint8_t> HmacSha1(const std::vector<uint8_t>& key, const std::vector<uint8_t>& msg) {
    std::vector<uint8_t> out(20);
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
        return {};
    BCRYPT_HASH_HANDLE h = nullptr;
    bool ok = NT_SUCCESS(BCryptCreateHash(alg, &h, nullptr, 0, (PUCHAR)key.data(), (ULONG)key.size(), 0)) &&
              NT_SUCCESS(BCryptHashData(h, (PUCHAR)msg.data(), (ULONG)msg.size(), 0)) &&
              NT_SUCCESS(BCryptFinishHash(h, out.data(), (ULONG)out.size(), 0));
    if (h) BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok ? out : std::vector<uint8_t>();
}

std::wstring TotpCode(const std::vector<uint8_t>& secret, int64_t step) {
    std::vector<uint8_t> counter(8);
    for (int i = 7; i >= 0; i--) {
        counter[i] = (uint8_t)(step & 0xFF);
        step >>= 8;
    }
    auto h = HmacSha1(secret, counter);
    if (h.size() != 20) return L"";
    int off = h[19] & 0x0F;
    uint32_t bin = ((h[off] & 0x7F) << 24) | (h[off + 1] << 16) | (h[off + 2] << 8) | h[off + 3];
    wchar_t buf[8];
    swprintf(buf, 8, L"%06u", bin % 1000000u);
    return buf;
}

int64_t TotpVerify(const std::vector<uint8_t>& secret, const std::wstring& code, int64_t unixNow, int64_t lastUsedStep) {
    std::wstring c;
    for (wchar_t ch : code)
        if (ch >= L'0' && ch <= L'9') c += ch;
    if (c.size() != 6 || secret.empty()) return -1;
    int64_t cur = unixNow / 30;
    for (int64_t step = cur - 1; step <= cur + 1; step++) {
        if (step <= lastUsedStep) continue;
        std::wstring expect = TotpCode(secret, step);
        int diff = 0;
        for (int i = 0; i < 6; i++) diff |= expect[i] ^ c[i];
        if (diff == 0) return step;
    }
    return -1;
}

static const wchar_t* kB32 = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

std::wstring Base32Encode(const std::vector<uint8_t>& data) {
    std::wstring out;
    uint32_t buffer = 0;
    int bits = 0;
    for (uint8_t b : data) {
        buffer = (buffer << 8) | b;
        bits += 8;
        while (bits >= 5) {
            out += kB32[(buffer >> (bits - 5)) & 31];
            bits -= 5;
        }
    }
    if (bits > 0) out += kB32[(buffer << (5 - bits)) & 31];
    return out;
}

std::vector<uint8_t> Base32Decode(const std::wstring& text) {
    std::vector<uint8_t> out;
    uint32_t buffer = 0;
    int bits = 0;
    for (wchar_t c : text) {
        if (c == L' ' || c == L'-' || c == L'=') continue;
        wchar_t u = (wchar_t)towupper(c);
        const wchar_t* p = wcschr(kB32, u);
        if (!p || !*p) return {};
        buffer = (buffer << 5) | (uint32_t)(p - kB32);
        bits += 5;
        if (bits >= 8) {
            out.push_back((uint8_t)((buffer >> (bits - 8)) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

}  // namespace gt
