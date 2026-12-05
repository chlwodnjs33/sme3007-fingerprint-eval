// 머리글(첫 줄)이 있는 CSV의 한 행.
//
// [연산자 오버로딩] operator[] 로 열 이름으로 값을 꺼낸다.   row["status"]
#pragma once
#include <memory>
#include <string>
#include <vector>

namespace fpe {

class CsvRow {
public:
    CsvRow(std::shared_ptr<const std::vector<std::string>> header, std::vector<std::string> values);
    std::string operator[](const std::string& column) const;  // 없는 열이면 빈 문자열
    double number(const std::string& column) const;           // 숫자로 변환 (없으면 0)

private:
    std::shared_ptr<const std::vector<std::string>> m_header;  // 모든 행이 같은 머리글을 공유
    std::vector<std::string> m_values;
};

}  // namespace fpe
