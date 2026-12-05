#include "eval/Csv.h"

#include <fstream>
#include <memory>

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
