#include "eval/CsvLine.h"

#include "eval/Csv.h"

namespace fpe {

void CsvLine::addField(const std::string& escaped) {
    if (!m_empty) m_text += ',';
    m_text += escaped;
    m_empty = false;
}

CsvLine& CsvLine::operator<<(const std::string& field) {
    addField(csvEscape(field));
    return *this;  // [연산자 체이닝] 자기 자신을 돌려주어 line << a << b 처럼 이어 쓸 수 있다
}
CsvLine& CsvLine::operator<<(const char* field) { return *this << std::string(field); }
CsvLine& CsvLine::operator<<(char field) { return *this << std::string(1, field); }
CsvLine& CsvLine::operator<<(int value) { return *this << std::to_string(value); }
CsvLine& CsvLine::operator<<(unsigned value) { return *this << std::to_string(value); }
CsvLine& CsvLine::operator<<(long long value) { return *this << std::to_string(value); }
CsvLine& CsvLine::operator<<(unsigned long long value) { return *this << std::to_string(value); }

}  // namespace fpe
