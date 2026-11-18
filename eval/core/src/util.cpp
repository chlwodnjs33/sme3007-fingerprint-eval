#include "eval/util.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fpe {

fs::path toPath(const std::string& utf8) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string toUtf8(const fs::path& p) {
    std::u8string s = p.u8string();
    return std::string(reinterpret_cast<const char*>(s.data()), s.size());
}

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
#else
std::wstring utf8ToWide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
std::string wideToUtf8(const std::wstring& w) { return std::string(w.begin(), w.end()); }
#endif

static std::tm localNow() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}

std::string nowIso() {
    std::tm tm = localNow();
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &tm);
    return b;
}

std::string nowCompact() {
    std::tm tm = localNow();
    char b[32];
    std::strftime(b, sizeof b, "%Y%m%d_%H%M%S", &tm);
    return b;
}

double monotonicMs() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

// ------------------------------------------------------------------------------------------- SHA-256
namespace {
struct Sha256 {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t buf[64];
    size_t used = 0;
    uint64_t bits = 0;
    static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void block(const uint8_t* p) {
        static const uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = (p[4 * i] << 24) | (p[4 * i + 1] << 16) | (p[4 * i + 2] << 8) | p[4 * i + 3];
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25), ch = (e & f) ^ (~e & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22), mj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + mj;
            hh = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += hh;
    }
    void update(const uint8_t* p, size_t n) {
        bits += 8ull * n;
        while (n > 0) {
            size_t take = std::min(n, 64 - used);
            std::memcpy(buf + used, p, take);
            used += take, p += take, n -= take;
            if (used == 64) block(buf), used = 0;
        }
    }
    std::string hex() {
        uint64_t total = bits;
        uint8_t pad = 0x80;
        update(&pad, 1);
        uint8_t z = 0;
        while (used != 56) update(&z, 1);
        uint8_t len[8];
        for (int i = 0; i < 8; ++i) len[i] = static_cast<uint8_t>(total >> (56 - 8 * i));
        update(len, 8);
        char out[65];
        for (int i = 0; i < 8; ++i) std::snprintf(out + 8 * i, 9, "%08x", h[i]);
        return std::string(out, 64);
    }
};
}  // namespace

std::string sha256(const void* data, size_t n) {
    Sha256 s;
    s.update(static_cast<const uint8_t*>(data), n);
    return s.hex();
}

std::string sha256File(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    Sha256 s;
    std::vector<char> b(1 << 16);
    while (f) {
        f.read(b.data(), static_cast<std::streamsize>(b.size()));
        s.update(reinterpret_cast<const uint8_t*>(b.data()), static_cast<size_t>(f.gcount()));
    }
    return s.hex();
}

// ------------------------------------------------------------------------------------------- strings / CSV
std::string csvEscape(const std::string& s) {
    if (s.find_first_of(",\"\r\n") == std::string::npos) return s;
    std::string o = "\"";
    for (char c : s) o += c == '"' ? std::string("\"\"") : std::string(1, c);
    return o + "\"";
}

std::vector<std::string> csvSplit(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool q = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (q) {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') cur += '"', ++i;
            else if (c == '"') q = false;
            else cur += c;
        } else if (c == '"') q = true;
        else if (c == ',') out.push_back(cur), cur.clear();
        else if (c != '\r' && c != '\n') cur += c;
    }
    out.push_back(cur);
    return out;
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string toLower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string formatDouble(double v, int decimals) {
    if (!std::isfinite(v)) return "N/A";
    char b[64];
    std::snprintf(b, sizeof b, "%.*f", decimals, v);
    return b;
}

// ------------------------------------------------------------------------------------------- files
bool readFileBytes(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    auto n = f.tellg();
    if (n < 0) return false;
    out.resize(static_cast<size_t>(n));
    f.seekg(0);
    if (n > 0) f.read(reinterpret_cast<char*>(out.data()), n);
    return static_cast<bool>(f) || f.eof();
}

bool writeFileBytes(const fs::path& p, const void* data, size_t n) {
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(static_cast<const char*>(data), static_cast<std::streamsize>(n));
    return static_cast<bool>(f);
}

bool writeTextFile(const fs::path& p, const std::string& utf8) { return writeFileBytes(p, utf8.data(), utf8.size()); }

// ------------------------------------------------------------------------------------------- PE inspection
namespace {
template <typename T>
bool rd(const std::vector<uint8_t>& b, size_t off, T& v) {
    if (off + sizeof(T) > b.size()) return false;
    std::memcpy(&v, b.data() + off, sizeof(T));
    return true;
}
}  // namespace

int dllPointerBits(const fs::path& dll, std::string* error) {
    std::vector<uint8_t> b;
    auto fail = [&](const char* m) { if (error) *error = m; return 0; };
    if (!readFileBytes(dll, b)) return fail("cannot read file");
    uint16_t mz = 0;
    uint32_t peOff = 0, sig = 0;
    uint16_t machine = 0;
    if (!rd(b, 0, mz) || mz != 0x5A4D) return fail("not a PE file (missing MZ header)");
    if (!rd(b, 0x3C, peOff) || !rd(b, peOff, sig) || sig != 0x00004550) return fail("not a PE file (missing PE signature)");
    if (!rd(b, peOff + 4, machine)) return fail("truncated PE header");
    if (machine == 0x014c) return 32;  // IMAGE_FILE_MACHINE_I386
    if (machine == 0x8664) return 64;  // IMAGE_FILE_MACHINE_AMD64
    return fail("unsupported machine type (only x86/x64 DLLs can be evaluated)");
}

std::vector<std::string> dllExports(const fs::path& dll) {
    std::vector<std::string> names;
    std::vector<uint8_t> b;
    if (!readFileBytes(dll, b)) return names;
    uint32_t peOff = 0;
    uint16_t machine = 0, nSec = 0, optSize = 0, magic = 0;
    if (!rd(b, 0x3C, peOff) || !rd(b, peOff + 4, machine) || !rd(b, peOff + 6, nSec) || !rd(b, peOff + 20, optSize))
        return names;
    const size_t opt = peOff + 24;
    if (!rd(b, opt, magic)) return names;
    const size_t dirOff = opt + (magic == 0x20b ? 112 : 96);  // data directory 0 = export table
    uint32_t expRva = 0;
    if (!rd(b, dirOff, expRva) || expRva == 0) return names;
    const size_t secTab = opt + optSize;
    auto rvaToOff = [&](uint32_t rva) -> size_t {
        for (uint16_t i = 0; i < nSec; ++i) {
            uint32_t va = 0, vsz = 0, raw = 0, rawSz = 0;
            size_t s = secTab + 40 * i;
            if (!rd(b, s + 8, vsz) || !rd(b, s + 12, va) || !rd(b, s + 16, rawSz) || !rd(b, s + 20, raw)) return 0;
            if (rva >= va && rva < va + std::max(vsz, rawSz)) return raw + (rva - va);
        }
        return 0;
    };
    size_t e = rvaToOff(expRva);
    uint32_t nNames = 0, namesRva = 0;
    if (!e || !rd(b, e + 24, nNames) || !rd(b, e + 32, namesRva)) return names;
    size_t nt = rvaToOff(namesRva);
    for (uint32_t i = 0; nt && i < nNames && i < 10000; ++i) {
        uint32_t r = 0;
        if (!rd(b, nt + 4 * i, r)) break;
        size_t o = rvaToOff(r);
        if (!o) continue;
        std::string s;
        while (o < b.size() && b[o] && s.size() < 256) s += static_cast<char>(b[o++]);
        names.push_back(s);
    }
    return names;
}

}  // namespace fpe
