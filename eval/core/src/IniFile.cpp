#include "eval/IniFile.h"

#include <fstream>
#include <sstream>

#include "eval/Errors.h"

namespace fpe {

std::string& IniFile::operator[](const std::string& key) {
    for (auto& [k, v] : m_entries)
        if (k == key) return v;
    m_entries.emplace_back(key, std::string());
    return m_entries.back().second;
}

std::string IniFile::operator[](const std::string& key) const {
    for (const auto& [k, v] : m_entries)
        if (k == key) return v;
    return {};
}

void IniFile::save(const fs::path& file, const std::string& comment) const {
    std::ostringstream o;
    o << "# " << comment << '\n';
    for (const auto& [k, v] : m_entries) o << k << '=' << v << '\n';
    writeTextFile(file, o.str());
}

IniFile IniFile::load(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) throw FileError("cannot open " + toUtf8(file));
    IniFile ini;
    for (std::string line; std::getline(in, line);) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq != std::string::npos) ini[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return ini;
}

}  // namespace fpe
