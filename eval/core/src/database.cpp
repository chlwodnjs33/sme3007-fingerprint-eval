#include "eval/database.h"

#include <algorithm>
#include <regex>
#include <set>

#include "eval/image.h"

namespace fpe {

namespace {
bool naturalLess(const std::string& a, const std::string& b) {
    // compare digit runs numerically so "2" < "10"
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (std::isdigit(static_cast<unsigned char>(a[i])) && std::isdigit(static_cast<unsigned char>(b[j]))) {
            size_t i2 = i, j2 = j;
            while (i2 < a.size() && std::isdigit(static_cast<unsigned char>(a[i2]))) ++i2;
            while (j2 < b.size() && std::isdigit(static_cast<unsigned char>(b[j2]))) ++j2;
            std::string x = a.substr(i, i2 - i), y = b.substr(j, j2 - j);
            x.erase(0, std::min(x.find_first_not_of('0'), x.size() - 1));
            y.erase(0, std::min(y.find_first_not_of('0'), y.size() - 1));
            if (x.size() != y.size()) return x.size() < y.size();
            if (x != y) return x < y;
            i = i2, j = j2;
        } else {
            if (a[i] != b[j]) return a[i] < b[j];
            ++i, ++j;
        }
    }
    return a.size() - i < b.size() - j;
}
}  // namespace

bool Database::scan(const fs::path& root, NamingScheme scheme, std::string* error) {
    *this = Database{};
    root_ = root;
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        if (error) *error = "not a folder: " + toUtf8(root);
        return false;
    }
    std::vector<fs::path> flat;                               // images directly in root
    std::map<std::string, std::vector<fs::path>> folders;     // images in first-level subfolders
    for (const auto& e : fs::directory_iterator(root, ec)) {
        if (e.is_regular_file() && isImageExtension(toLower(toUtf8(e.path().extension())))) flat.push_back(e.path());
        else if (e.is_directory())
            for (const auto& f : fs::directory_iterator(e.path(), ec))
                if (f.is_regular_file() && isImageExtension(toLower(toUtf8(f.path().extension()))))
                    folders[toUtf8(e.path().filename())].push_back(f.path());
    }

    static const std::regex underscore(R"(^(.+)_(\d+)$)");
    auto tryUnderscore = [&]() {
        if (flat.empty()) return false;
        for (const auto& p : flat) {
            std::smatch m;
            std::string stem = toUtf8(p.stem());
            if (!std::regex_match(stem, m, underscore)) return false;
        }
        for (const auto& p : flat) {
            std::smatch m;
            std::string stem = toUtf8(p.stem());
            std::regex_match(stem, m, underscore);
            samples_.push_back({stem, m[1].str(), std::stoi(m[2].str()), p});
        }
        scheme_ = NamingScheme::SubjectUnderscore;
        return true;
    };
    auto tryFolders = [&]() {
        if (folders.empty()) return false;
        for (auto& [sub, files] : folders) {
            std::sort(files.begin(), files.end(),
                      [](const fs::path& a, const fs::path& b) { return naturalLess(toUtf8(a.filename()), toUtf8(b.filename())); });
            int k = 1;
            for (const auto& f : files) samples_.push_back({sub + "/" + toUtf8(f.stem()), sub, k++, f});
        }
        scheme_ = NamingScheme::FolderPerSubject;
        return true;
    };

    bool ok = false;
    if (scheme == NamingScheme::SubjectUnderscore) ok = tryUnderscore();
    else if (scheme == NamingScheme::FolderPerSubject) ok = tryFolders();
    else ok = tryUnderscore() || tryFolders();
    if (!ok || samples_.empty()) {
        if (error)
            *error = scheme == NamingScheme::SubjectUnderscore
                         ? "no files named <subject>_<index> (e.g. 101_1.tif) in " + toUtf8(root)
                     : scheme == NamingScheme::FolderPerSubject
                         ? "no subject subfolders with images in " + toUtf8(root)
                         : "no fingerprint images found (expected <subject>_<index>.tif or one folder per subject)";
        samples_.clear();
        return false;
    }

    std::sort(samples_.begin(), samples_.end(), [](const Sample& a, const Sample& b) {
        if (a.subject != b.subject) return naturalLess(a.subject, b.subject);
        return a.index < b.index;
    });
    for (int i = 0; i < static_cast<int>(samples_.size()); ++i) {
        const Sample& s = samples_[i];
        if (byId_.count(s.id)) {
            if (error) *error = "duplicate sample name: " + s.id;
            samples_.clear();
            return false;
        }
        byId_[s.id] = i;
        if (!bySubject_.count(s.subject)) subjects_.push_back(s.subject);
        bySubject_[s.subject].push_back(i);
    }
    return true;
}

const std::vector<int>& Database::samplesOf(const std::string& subject) const {
    static const std::vector<int> empty;
    auto it = bySubject_.find(subject);
    return it == bySubject_.end() ? empty : it->second;
}

int Database::findSample(const std::string& id) const {
    auto it = byId_.find(id);
    return it == byId_.end() ? -1 : it->second;
}

size_t Database::computeContentHashes() {
    hashes_.assign(samples_.size(), {});
    std::map<std::string, int> seen;
    size_t dup = 0;
    for (size_t i = 0; i < samples_.size(); ++i) {
        hashes_[i] = sha256File(samples_[i].path);
        if (!hashes_[i].empty() && !seen.emplace(hashes_[i], static_cast<int>(i)).second) ++dup;
    }
    return dup;
}

std::vector<std::vector<int>> Database::duplicateGroups() const {
    std::map<std::string, std::vector<int>> g;
    for (size_t i = 0; i < hashes_.size(); ++i)
        if (!hashes_[i].empty()) g[hashes_[i]].push_back(static_cast<int>(i));
    std::vector<std::vector<int>> out;
    for (auto& [h, v] : g)
        if (v.size() > 1) out.push_back(v);
    return out;
}

std::string Database::schemeName() const {
    switch (scheme_) {
        case NamingScheme::SubjectUnderscore: return "<subject>_<index>";
        case NamingScheme::FolderPerSubject: return "folder per subject";
        default: return "auto";
    }
}

std::string Database::summary() const {
    std::map<size_t, int> counts;
    for (const auto& s : subjects_) counts[samplesOf(s).size()]++;
    std::string out = std::to_string(samples_.size()) + " images, " + std::to_string(subjects_.size()) + " subjects";
    if (counts.size() == 1) out += " x " + std::to_string(counts.begin()->first) + " impressions";
    else {
        out += " (";
        bool first = true;
        for (auto& [n, c] : counts) {
            out += (first ? "" : ", ") + std::to_string(c) + "x" + std::to_string(n);
            first = false;
        }
        out += " impressions)";
    }
    return out;
}

}  // namespace fpe
