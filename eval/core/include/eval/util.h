// Small utilities shared by the evaluator: UTF-8 paths, time, hashing, CSV, DLL inspection.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace fpe {

namespace fs = std::filesystem;

// All strings in the evaluator are UTF-8. Convert at the filesystem / Win32 boundary only.
fs::path toPath(const std::string& utf8);
std::string toUtf8(const fs::path& p);
std::wstring utf8ToWide(const std::string& s);
std::string wideToUtf8(const std::wstring& w);

std::string nowIso();             // 2026-11-18 14:03:05
std::string nowCompact();         // 20261118_140305
double monotonicMs();             // steady clock in milliseconds

std::string sha256File(const fs::path& p);  // lowercase hex, empty on error
std::string sha256(const void* data, size_t n);

// CSV
std::string csvEscape(const std::string& s);
std::vector<std::string> csvSplit(const std::string& line);  // RFC-4180 quoting

std::string trim(const std::string& s);
std::string toLower(std::string s);
std::string formatDouble(double v, int decimals);

// Portable-executable inspection of a DLL: 32, 64, or 0 if not a valid x86/x64 PE image.
int dllPointerBits(const fs::path& dll, std::string* error = nullptr);
// Names exported by a DLL (empty on error).
std::vector<std::string> dllExports(const fs::path& dll);

bool readFileBytes(const fs::path& p, std::vector<uint8_t>& out);
bool writeFileBytes(const fs::path& p, const void* data, size_t n);
bool writeTextFile(const fs::path& p, const std::string& utf8);

}  // namespace fpe
