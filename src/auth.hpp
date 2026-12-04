// Password hashing: PBKDF2-HMAC-SHA256 with a random salt, written from the
// published standards (FIPS 180-4 for SHA-256, RFC 2104 HMAC, RFC 8018 PBKDF2).
// Stored as "pbkdf2:sha256:<iterations>$<salt>$<hex digest>".
#pragma once
#include <cstdint>
#include <chrono>
#include <cstring>
#include <algorithm>
#include <random>
#include <string>
#include <vector>

namespace auth {

class Sha256 {
    uint32_t h_[8];
    uint8_t buf_[64];
    uint64_t len_ = 0;
    size_t used_ = 0;
    static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void block(const uint8_t* p) {
        static const uint32_t K[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
            0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
            0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
            0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
            0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
            0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
            uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
    }
public:
    Sha256() { const uint32_t init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
               std::memcpy(h_, init, sizeof h_); }
    void update(const uint8_t* p, size_t n) {
        len_ += n;
        while (n) {
            size_t take = std::min(n, 64 - used_);
            std::memcpy(buf_ + used_, p, take); used_ += take; p += take; n -= take;
            if (used_ == 64) { block(buf_); used_ = 0; }
        }
    }
    void update(const std::string& s) { update((const uint8_t*)s.data(), s.size()); }
    std::vector<uint8_t> digest() {
        uint64_t bits = len_ * 8;
        uint8_t pad = 0x80; update(&pad, 1);
        uint8_t zero = 0; while (used_ != 56) update(&zero, 1);
        uint8_t L[8]; for (int i = 0; i < 8; ++i) L[i] = (uint8_t)(bits >> (56 - 8 * i));
        update(L, 8);
        std::vector<uint8_t> out(32);
        for (int i = 0; i < 8; ++i) for (int j = 0; j < 4; ++j) out[4 * i + j] = (uint8_t)(h_[i] >> (24 - 8 * j));
        return out;
    }
};

inline std::vector<uint8_t> hmac_sha256(const std::string& key, const std::vector<uint8_t>& msg) {
    std::string k = key;
    if (k.size() > 64) { Sha256 s; s.update(k); auto d = s.digest(); k.assign(d.begin(), d.end()); }
    k.resize(64, '\0');
    std::string ipad(64, 0), opad(64, 0);
    for (int i = 0; i < 64; ++i) { ipad[i] = (char)(k[i] ^ 0x36); opad[i] = (char)(k[i] ^ 0x5c); }
    Sha256 in; in.update(ipad); in.update(msg.data(), msg.size());
    auto inner = in.digest();
    Sha256 out; out.update(opad); out.update(inner.data(), inner.size());
    return out.digest();
}

inline std::string hex(const std::vector<uint8_t>& v) {
    static const char* d = "0123456789abcdef";
    std::string s;
    for (uint8_t b : v) { s.push_back(d[b >> 4]); s.push_back(d[b & 15]); }
    return s;
}

// PBKDF2-HMAC-SHA256, one 32-byte block.
inline std::string pbkdf2(const std::string& password, const std::string& salt, int iterations) {
    std::vector<uint8_t> m(salt.begin(), salt.end());
    m.insert(m.end(), {0, 0, 0, 1});
    std::vector<uint8_t> u = hmac_sha256(password, m), t = u;
    for (int i = 1; i < iterations; ++i) {
        u = hmac_sha256(password, u);
        for (size_t j = 0; j < t.size(); ++j) t[j] ^= u[j];
    }
    return hex(t);
}

inline std::string random_token(size_t bytes = 16) {
    static thread_local std::mt19937_64 rng(std::random_device{}() ^ (uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::vector<uint8_t> v(bytes);
    for (auto& b : v) b = (uint8_t)(rng() & 0xff);
    return hex(v);
}

constexpr int ITERATIONS = 20000;

inline std::string hash_password(const std::string& password) {
    std::string salt = random_token(8);
    return "pbkdf2:sha256:" + std::to_string(ITERATIONS) + "$" + salt + "$" + pbkdf2(password, salt, ITERATIONS);
}

inline bool check_password(const std::string& stored, const std::string& password) {
    size_t a = stored.find('$'), b = stored.find('$', a + 1);
    if (a == std::string::npos || b == std::string::npos) return false;
    int iters = std::stoi(stored.substr(stored.rfind(':', a) + 1, a));
    std::string salt = stored.substr(a + 1, b - a - 1), want = stored.substr(b + 1);
    std::string got = pbkdf2(password, salt, iters);
    unsigned diff = got.size() ^ want.size();                       // constant-time compare
    for (size_t i = 0; i < got.size() && i < want.size(); ++i) diff |= (unsigned)(got[i] ^ want[i]);
    return diff == 0;
}

}  // namespace auth
