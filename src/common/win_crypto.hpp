#pragma once
// Native Windows CNG Crypto: Base64, SHA-256, HMAC-SHA-256, UUIDv4 & AES-256-GCM (ShuJi Companion v1.1)
#include "win_str_fs.hpp"
#include <bcrypt.h>

namespace shuji {

inline std::string base64_encode(const uint8_t* data, size_t len) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < len) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        if (i + 2 < len) v |= static_cast<uint32_t>(data[i + 2]);
        out.push_back(T[(v >> 18) & 63]);
        out.push_back(T[(v >> 12) & 63]);
        out.push_back((i + 1 < len) ? T[(v >> 6) & 63] : '=');
        out.push_back((i + 2 < len) ? T[v & 63] : '=');
    }
    return out;
}

inline bool base64_decode(const std::string& in, std::vector<uint8_t>& out) {
    static int8_t D[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; ++i) D[i] = -1;
        const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) D[static_cast<unsigned char>(T[i])] = static_cast<int8_t>(i);
        init = true;
    }
    out.clear();
    uint32_t val = 0;
    int valb = -8;
    for (unsigned char c : in) {
        if (c == '=') break;
        if (c == ' ' || c == '\r' || c == '\n' || c == '\t') continue;
        int8_t d = D[c];
        if (d < 0) return false;
        val = (val << 6) + static_cast<uint32_t>(d);
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return true;
}

inline std::string bytes_to_hex(const uint8_t* p, size_t n) {
    static const char* H = "0123456789abcdef";
    std::string out;
    out.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(H[p[i] >> 4]);
        out.push_back(H[p[i] & 0xF]);
    }
    return out;
}

inline bool cng_random_bytes(uint8_t* dst, size_t len) {
    return BCryptGenRandom(nullptr, dst, static_cast<ULONG>(len), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

inline std::string generate_uuid_v4() {
    uint8_t b[16] = {};
    cng_random_bytes(b, 16);
    b[6] = static_cast<uint8_t>((b[6] & 0x0F) | 0x40);
    b[8] = static_cast<uint8_t>((b[8] & 0x3F) | 0x80);
    char buf[40];
    std::snprintf(buf, sizeof(buf),
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
        b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
    return buf;
}

inline std::string sha256_hex(const void* data, size_t len) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    uint8_t digest[32] = {};
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0) {
            if (len > 0) {
                BCryptHashData(hHash, reinterpret_cast<PUCHAR>(const_cast<void*>(data)), static_cast<ULONG>(len), 0);
            }
            BCryptFinishHash(hHash, digest, 32, 0);
            BCryptDestroyHash(hHash);
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return bytes_to_hex(digest, 32);
}

inline std::string hmac_sha256_hex(const std::string& key_str, const std::string& message) {
    if (key_str.empty()) return {};
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    uint8_t digest[32] = {};
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) == 0) {
        if (BCryptCreateHash(hAlg, &hHash, nullptr, 0,
                             reinterpret_cast<PUCHAR>(const_cast<char*>(key_str.data())),
                             static_cast<ULONG>(key_str.size()), 0) == 0) {
            if (!message.empty()) {
                BCryptHashData(hHash, reinterpret_cast<PUCHAR>(const_cast<char*>(message.data())),
                               static_cast<ULONG>(message.size()), 0);
            }
            BCryptFinishHash(hHash, digest, 32, 0);
            BCryptDestroyHash(hHash);
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return bytes_to_hex(digest, 32);
}

inline std::string sha256_file_hex(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    uint8_t digest[32] = {};
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
    if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return {};
    }
    std::vector<uint8_t> buf(65536);
    while (f) {
        f.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        auto got = static_cast<ULONG>(f.gcount());
        if (got > 0) BCryptHashData(hHash, buf.data(), got, 0);
    }
    BCryptFinishHash(hHash, digest, 32, 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return bytes_to_hex(digest, 32);
}

inline bool aes256_gcm_encrypt(
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& iv,
    const std::string& aad,
    const std::string& plain,
    std::vector<uint8_t>& ct_out,
    std::vector<uint8_t>& tag_out)
{
    if (key.size() != 32 || iv.size() != 12) return false;
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE,
                reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                sizeof(BCRYPT_CHAIN_MODE_GCM), 0) == 0) {
            if (BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0,
                    const_cast<PUCHAR>(key.data()), 32, 0) == 0) {
                BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
                BCRYPT_INIT_AUTH_MODE_INFO(info);
                info.pbNonce = const_cast<PUCHAR>(iv.data());
                info.cbNonce = 12;
                info.pbAuthData = aad.empty() ? nullptr : reinterpret_cast<PUCHAR>(const_cast<char*>(aad.data()));
                info.cbAuthData = static_cast<ULONG>(aad.size());
                tag_out.assign(16, 0);
                info.pbTag = tag_out.data();
                info.cbTag = 16;

                ct_out.assign(plain.size(), 0);
                ULONG cbRes = 0;
                NTSTATUS st = BCryptEncrypt(
                    hKey,
                    plain.empty() ? nullptr : reinterpret_cast<PUCHAR>(const_cast<char*>(plain.data())),
                    static_cast<ULONG>(plain.size()),
                    &info, nullptr, 0,
                    ct_out.empty() ? nullptr : ct_out.data(),
                    static_cast<ULONG>(ct_out.size()),
                    &cbRes, 0);
                if (st == 0) {
                    ct_out.resize(cbRes);
                    ok = true;
                }
                BCryptDestroyKey(hKey);
            }
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return ok;
}

inline bool aes256_gcm_decrypt(
    const std::vector<uint8_t>& key,
    const std::vector<uint8_t>& iv,
    const std::string& aad,
    const std::vector<uint8_t>& ct,
    const std::vector<uint8_t>& tag,
    std::string& plain_out)
{
    if (key.size() != 32 || iv.size() != 12 || tag.size() != 16) return false;
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0) == 0) {
        if (BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE,
                reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                sizeof(BCRYPT_CHAIN_MODE_GCM), 0) == 0) {
            if (BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0,
                    const_cast<PUCHAR>(key.data()), 32, 0) == 0) {
                BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
                BCRYPT_INIT_AUTH_MODE_INFO(info);
                info.pbNonce = const_cast<PUCHAR>(iv.data());
                info.cbNonce = 12;
                info.pbAuthData = aad.empty() ? nullptr : reinterpret_cast<PUCHAR>(const_cast<char*>(aad.data()));
                info.cbAuthData = static_cast<ULONG>(aad.size());
                info.pbTag = const_cast<PUCHAR>(tag.data());
                info.cbTag = 16;

                plain_out.assign(ct.size(), '\0');
                ULONG cbRes = 0;
                NTSTATUS st = BCryptDecrypt(
                    hKey,
                    ct.empty() ? nullptr : const_cast<PUCHAR>(ct.data()),
                    static_cast<ULONG>(ct.size()),
                    &info, nullptr, 0,
                    plain_out.empty() ? nullptr : reinterpret_cast<PUCHAR>(plain_out.data()),
                    static_cast<ULONG>(plain_out.size()),
                    &cbRes, 0);
                if (st == 0) {
                    plain_out.resize(cbRes);
                    ok = true;
                }
                BCryptDestroyKey(hKey);
            }
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return ok;
}

} // namespace shuji
