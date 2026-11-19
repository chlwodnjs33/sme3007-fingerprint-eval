// 여러 클래스가 함께 쓰는 작은 도구 함수들 (경로·문자열 변환, 시각, 파일 읽기/쓰기).
//
// 평가 프로그램 안의 모든 문자열은 UTF-8이다. 한글 경로를 다루기 위해 파일 시스템/Win32 API와 만나는
// 곳에서만 변환한다.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace fpe {

namespace fs = std::filesystem;  // [네임스페이스 별칭] 긴 이름을 짧게 부른다

// ---- 문자열 <-> 경로 변환
fs::path toPath(const std::string& utf8);
std::string toUtf8(const fs::path& path);
std::wstring utf8ToWide(const std::string& text);
std::string wideToUtf8(const std::wstring& text);

// ---- 시각
std::string nowIso();      // 2026-11-18 14:03:05
std::string nowCompact();  // 20261118_140305 (폴더 이름용)
double monotonicMs();      // 시간 측정용 단조 증가 시계 (밀리초)

// ---- 문자열
std::string trim(const std::string& text);
std::string toLower(std::string text);
std::string formatDouble(double value, int decimals);  // 무한대/NaN이면 "N/A"
std::string escapeXml(const std::string& text);        // & < > " 를 XML/HTML 엔티티로

// ---- 파일 (실패하면 FileError 예외)
std::vector<uint8_t> readFile(const fs::path& path);
void writeFile(const fs::path& path, const void* data, size_t size);  // 상위 폴더가 없으면 만든다
void writeTextFile(const fs::path& path, const std::string& utf8);

}  // namespace fpe
