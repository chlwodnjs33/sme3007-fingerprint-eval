#include "eval/Database.h"

#include <algorithm>
#include <cctype>
#include <regex>

#include "eval/Errors.h"
#include "eval/Image.h"
#include "eval/Sha256.h"

namespace fpe {

namespace {
// 숫자 부분은 수의 크기로 비교하는 "자연 정렬": "2" < "10"
bool naturalLess(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (std::isdigit(static_cast<unsigned char>(a[i])) && std::isdigit(static_cast<unsigned char>(b[j]))) {
            size_t i2 = i, j2 = j;
            while (i2 < a.size() && std::isdigit(static_cast<unsigned char>(a[i2]))) ++i2;
            while (j2 < b.size() && std::isdigit(static_cast<unsigned char>(b[j2]))) ++j2;
            std::string x = a.substr(i, i2 - i), y = b.substr(j, j2 - j);
            x.erase(0, std::min(x.find_first_not_of('0'), x.size() - 1));  // 앞의 0 제거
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

bool isImageFile(const fs::directory_entry& e) {
    return e.is_regular_file() && isImageExtension(toLower(toUtf8(e.path().extension())));
}
}  // namespace

void Database::scan(const fs::path& root, NamingScheme scheme) {
    *this = Database{};  // 이전 내용 지우기
    m_root = root;
    std::error_code ec;
    if (!fs::is_directory(root, ec)) throw DatabaseError("not a folder: " + toUtf8(root));

    std::vector<fs::path> files;                             // root 바로 아래 영상
    std::map<std::string, std::vector<fs::path>> folders;    // 하위 폴더별 영상
    for (const auto& entry : fs::directory_iterator(root, ec)) {
        if (isImageFile(entry)) {
            files.push_back(entry.path());
        } else if (entry.is_directory()) {
            for (const auto& inner : fs::directory_iterator(entry.path(), ec))
                if (isImageFile(inner)) folders[toUtf8(entry.path().filename())].push_back(inner.path());
        }
    }

    bool found = false;
    if (scheme == NamingScheme::SubjectUnderscore) found = scanUnderscoreNames(files);
    else if (scheme == NamingScheme::FolderPerSubject) found = scanSubjectFolders(folders);
    else found = scanUnderscoreNames(files) || scanSubjectFolders(folders);
    if (!found || m_samples.empty()) {
        m_samples.clear();
        if (scheme == NamingScheme::SubjectUnderscore)
            throw DatabaseError("no files named <subject>_<index> (e.g. 101_1.tif) in " + toUtf8(root));
        if (scheme == NamingScheme::FolderPerSubject) throw DatabaseError("no subject subfolders with images in " + toUtf8(root));
        throw DatabaseError("no fingerprint images found (expected <subject>_<index>.tif or one folder per subject)");
    }
    buildIndex();
}

bool Database::scanUnderscoreNames(const std::vector<fs::path>& files) {
    static const std::regex pattern(R"(^(.+)_(\d+)$)");  // <손가락>_<순번>
    if (files.empty()) return false;
    for (const fs::path& f : files)  // 모든 파일이 규칙에 맞아야 이 방식으로 인정
        if (!std::regex_match(toUtf8(f.stem()), pattern)) return false;
    for (const fs::path& f : files) {
        const std::string stem = toUtf8(f.stem());
        std::smatch m;
        std::regex_match(stem, m, pattern);
        m_samples.push_back({stem, m[1].str(), std::stoi(m[2].str()), f});
    }
    m_scheme = NamingScheme::SubjectUnderscore;
    return true;
}

bool Database::scanSubjectFolders(std::map<std::string, std::vector<fs::path>>& folders) {
    if (folders.empty()) return false;
    for (auto& [subject, files] : folders) {
        std::sort(files.begin(), files.end(),
                  [](const fs::path& a, const fs::path& b) { return naturalLess(toUtf8(a.filename()), toUtf8(b.filename())); });
        int index = 1;
        for (const fs::path& f : files) m_samples.push_back({subject + "/" + toUtf8(f.stem()), subject, index++, f});
    }
    m_scheme = NamingScheme::FolderPerSubject;
    return true;
}

void Database::buildIndex() {
    std::sort(m_samples.begin(), m_samples.end(), [](const Sample& a, const Sample& b) {
        if (a.subject != b.subject) return naturalLess(a.subject, b.subject);
        return a.index < b.index;
    });
    for (int i = 0; i < static_cast<int>(m_samples.size()); ++i) {
        const Sample& s = m_samples[i];
        if (m_byId.count(s.id)) {
            m_samples.clear();
            throw DatabaseError("duplicate sample name: " + s.id);
        }
        m_byId[s.id] = i;
        if (!m_bySubject.count(s.subject)) m_subjects.push_back(s.subject);
        m_bySubject[s.subject].push_back(i);
    }
}

const std::vector<int>& Database::samplesOf(const std::string& subject) const {
    static const std::vector<int> empty;
    auto it = m_bySubject.find(subject);
    return it == m_bySubject.end() ? empty : it->second;
}

int Database::findSample(const std::string& id) const {
    auto it = m_byId.find(id);
    return it == m_byId.end() ? -1 : it->second;
}

// 영상의 화소 해시. 같은 영상을 다른 형식(TIFF / BMP / PGM / RAW)으로 저장해도 같은 값이 나오도록
// 파일 전체가 아니라 읽어 들인 화소만 해시한다. RAW 파일은 머리말이 없어 파일 자체가 화소이다.
// 읽을 수 없는 파일은 파일 전체의 해시를 쓴다 (평가 전 사전 점검에서 따로 알려 준다).
std::string Database::pixelHash(const fs::path& path) {
    if (toLower(toUtf8(path.extension())) != ".raw") {
        try {
            const GrayImage image = loadImage(path);
            return Sha256::ofData(image.pixels.data(), image.pixels.size());
        } catch (const ImageError&) {
            // 아래에서 파일 해시로 대신한다
        }
    }
    return Sha256::ofFile(path);
}

size_t Database::computeContentHashes() {
    m_hashes.assign(m_samples.size(), {});
    std::map<std::string, int> seen;
    size_t duplicates = 0;
    for (size_t i = 0; i < m_samples.size(); ++i) {
        m_hashes[i] = pixelHash(m_samples[i].path);
        if (!m_hashes[i].empty() && !seen.emplace(m_hashes[i], static_cast<int>(i)).second) ++duplicates;
    }
    return duplicates;
}

bool Database::sameContent(int a, int b) const {
    return !m_hashes.empty() && !m_hashes[a].empty() && m_hashes[a] == m_hashes[b];
}

std::vector<std::vector<int>> Database::duplicateGroups() const {
    std::map<std::string, std::vector<int>> groups;
    for (size_t i = 0; i < m_hashes.size(); ++i)
        if (!m_hashes[i].empty()) groups[m_hashes[i]].push_back(static_cast<int>(i));
    std::vector<std::vector<int>> out;
    for (auto& [hash, members] : groups)
        if (members.size() > 1) out.push_back(members);
    return out;
}

std::string Database::schemeName() const {
    switch (m_scheme) {
        case NamingScheme::SubjectUnderscore: return "<subject>_<index>";
        case NamingScheme::FolderPerSubject: return "folder per subject";
        default: return "auto";
    }
}

std::string Database::summary() const {
    std::map<size_t, int> histogram;  // 손가락당 영상 수 → 손가락 수
    for (const std::string& s : m_subjects) histogram[samplesOf(s).size()]++;
    std::string out = std::to_string(m_samples.size()) + " images, " + std::to_string(m_subjects.size()) + " subjects";
    if (histogram.size() == 1) return out + " x " + std::to_string(histogram.begin()->first) + " impressions";
    out += " (";
    bool first = true;
    for (auto& [impressions, subjects] : histogram) {
        out += (first ? "" : ", ") + std::to_string(subjects) + "x" + std::to_string(impressions);
        first = false;
    }
    return out + " impressions)";
}

}  // namespace fpe
