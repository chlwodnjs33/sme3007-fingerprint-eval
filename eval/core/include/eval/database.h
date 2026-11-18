// Test database: image files grouped by subject (finger).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "eval/util.h"

namespace fpe {

struct Sample {
    std::string id;        // unique name shown in logs/plans, e.g. "101_3" or "sub01/3"
    std::string subject;   // finger identity
    int index = 0;         // impression number within the subject (for "first"/"selected" rules)
    fs::path path;
};

enum class NamingScheme {
    Auto,             // try SubjectUnderscore, then FolderPerSubject
    SubjectUnderscore,  // <subject>_<index>.<ext>   (FVC: 101_1.tif)
    FolderPerSubject,   // <subject>/<anything>.<ext> (index = order within folder)
};

class Database {
public:
    // Scans `root` for supported images. Returns false (with error) if nothing usable is found.
    bool scan(const fs::path& root, NamingScheme scheme, std::string* error);

    const fs::path& root() const { return root_; }
    const std::vector<Sample>& samples() const { return samples_; }
    const std::vector<std::string>& subjects() const { return subjects_; }
    // sample indices of a subject sorted by impression index
    const std::vector<int>& samplesOf(const std::string& subject) const;
    int findSample(const std::string& id) const;  // -1 if unknown
    NamingScheme scheme() const { return scheme_; }
    std::string schemeName() const;
    // impression-count histogram summary like "10 subjects x 8 impressions"
    std::string summary() const;

    // Content hashes (SHA-256 of the files) to detect the same image stored under different names.
    // Returns the number of samples that duplicate an earlier one.
    size_t computeContentHashes();
    bool sameContent(int a, int b) const {
        return !hashes_.empty() && !hashes_[a].empty() && hashes_[a] == hashes_[b];
    }
    // groups of sample indices with identical content (size >= 2)
    std::vector<std::vector<int>> duplicateGroups() const;

private:
    fs::path root_;
    NamingScheme scheme_ = NamingScheme::Auto;
    std::vector<Sample> samples_;
    std::vector<std::string> subjects_;
    std::map<std::string, std::vector<int>> bySubject_;
    std::map<std::string, int> byId_;
    std::vector<std::string> hashes_;
};

}  // namespace fpe
