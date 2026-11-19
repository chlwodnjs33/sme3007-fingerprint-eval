// CSV 파일 쓰기/읽기 (로그, 시험 계획, 결과 데이터).
//
// [연산자 오버로딩]
//   CsvLine  : operator<< 로 칸을 하나씩 붙인다.      line << "KISA_Enroll" << id << ret;
//   CsvRow   : operator[] 로 열 이름으로 값을 꺼낸다.  row["status"]
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "eval/Util.h"

namespace fpe {

std::string csvEscape(const std::string& field);             // 쉼표·따옴표가 있으면 "..." 로 감싼다
std::vector<std::string> csvSplit(const std::string& line);  // 따옴표를 고려해 한 줄을 칸으로 나눈다

// CSV 한 줄을 만드는 클래스.
class CsvLine {
public:
    CsvLine& operator<<(const std::string& field);
    CsvLine& operator<<(const char* field);
    CsvLine& operator<<(char field);
    CsvLine& operator<<(int value);
    CsvLine& operator<<(unsigned value);
    CsvLine& operator<<(long long value);
    CsvLine& operator<<(unsigned long long value);

    const std::string& str() const { return m_text; }

private:
    void addField(const std::string& escaped);
    std::string m_text;
    bool m_empty = true;
};

// 머리글(첫 줄)이 있는 CSV의 한 행.
class CsvRow {
public:
    CsvRow(std::shared_ptr<const std::vector<std::string>> header, std::vector<std::string> values);
    std::string operator[](const std::string& column) const;  // 없는 열이면 빈 문자열
    double number(const std::string& column) const;           // 숫자로 변환 (없으면 0)

private:
    std::shared_ptr<const std::vector<std::string>> m_header;  // 모든 행이 같은 머리글을 공유
    std::vector<std::string> m_values;
};

// 머리글이 있는 CSV 파일 전체를 읽는다. (파일이 없으면 FileError)
std::vector<CsvRow> readCsvTable(const fs::path& file);

}  // namespace fpe
