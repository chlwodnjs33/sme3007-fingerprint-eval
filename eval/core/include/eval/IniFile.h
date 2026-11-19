// "키=값" 형식의 설정 파일 (run.ini).
//
// [연산자 오버로딩: 첨자 연산자]
//   ini["dll"] = "C:/a.dll";          // 비const 버전: 값을 쓴다 (없으면 새로 만든다)
//   std::string dll = ini["dll"];     // const 버전: 값을 읽는다 (없으면 빈 문자열)
// 키는 넣은 순서대로 저장된다.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "eval/Util.h"

namespace fpe {

class IniFile {
public:
    std::string& operator[](const std::string& key);
    std::string operator[](const std::string& key) const;

    void save(const fs::path& file, const std::string& comment) const;  // 실패하면 FileError
    static IniFile load(const fs::path& file);                          // 파일이 없으면 FileError

private:
    std::vector<std::pair<std::string, std::string>> m_entries;
};

}  // namespace fpe
