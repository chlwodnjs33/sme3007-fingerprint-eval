#include "eval/Csv.h"

#include <cstdlib>
#include <fstream>

#include "eval/Errors.h"

namespace fpe {

std::string csvEscape(const std::string& field) {
    if (field.find_first_of(",\"\r\n") == std::string::npos) return field;
    std::string out = "\"";
    for (char c : field) out += (c == '"') ? std::string("\"\"") : std::string(1, c);
    return out + "\"";
}

std::vector<std::string> csvSplit(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (quoted) {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') current += '"', ++i;  // "" -> "
            else if (c == '"') quoted = false;
            else current += c;
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            fields.push_back(current);
            current.clear();
        } else if (c != '\r' && c != '\n') {
            current += c;
        }
    }
    fields.push_back(current);
    return fields;
}

// ------------------------------------------------------------------ CsvLine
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

// ------------------------------------------------------------------ CsvRow
CsvRow::CsvRow(std::shared_ptr<const std::vector<std::string>> header, std::vector<std::string> values)
    : m_header(std::move(header)), m_values(std::move(values)) {}

std::string CsvRow::operator[](const std::string& column) const {
    for (size_t i = 0; i < m_header->size() && i < m_values.size(); ++i)
        if ((*m_header)[i] == column) return m_values[i];
    return {};
}

double CsvRow::number(const std::string& column) const { return std::atof((*this)[column].c_str()); }

// ------------------------------------------------------------------ 파일 읽기
std::vector<CsvRow> readCsvTable(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) throw FileError("cannot open " + toUtf8(file));
    std::vector<CsvRow> rows;
    std::shared_ptr<std::vector<std::string>> header;
    for (std::string line; std::getline(in, line);) {
        if (!header) {
            if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);  // UTF-8 BOM
            header = std::make_shared<std::vector<std::string>>(csvSplit(line));
            continue;
        }
        if (trim(line).empty()) continue;
        rows.emplace_back(header, csvSplit(line));
    }
    return rows;
}

}  // namespace fpe
