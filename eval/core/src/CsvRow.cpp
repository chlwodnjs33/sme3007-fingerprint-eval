#include "eval/CsvRow.h"

#include <cstdlib>

namespace fpe {

CsvRow::CsvRow(std::shared_ptr<const std::vector<std::string>> header, std::vector<std::string> values)
    : m_header(std::move(header)), m_values(std::move(values)) {}

std::string CsvRow::operator[](const std::string& column) const {
    for (size_t i = 0; i < m_header->size() && i < m_values.size(); ++i)
        if ((*m_header)[i] == column) return m_values[i];
    return {};
}

double CsvRow::number(const std::string& column) const { return std::atof((*this)[column].c_str()); }

}  // namespace fpe
