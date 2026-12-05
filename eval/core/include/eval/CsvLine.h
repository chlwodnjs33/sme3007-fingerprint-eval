// CSV 한 줄을 만드는 클래스.
//
// [연산자 오버로딩] operator<< 로 칸을 하나씩 붙인다.   line << "KISA_Enroll" << id << ret;
#pragma once
#include <string>

namespace fpe {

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

}  // namespace fpe
