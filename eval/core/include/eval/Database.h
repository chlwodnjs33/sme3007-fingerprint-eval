// 테스트 DB: 폴더 안의 지문 영상들을 손가락(subject)별로 묶어 관리한다.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "eval/Util.h"

namespace fpe {

// 영상 한 장
struct Sample {
    std::string id;       // 로그·계획 파일에 쓰는 고유 이름 (예: "101_3", "sub01/3")
    std::string subject;  // 손가락 이름 (같은 손가락 = 본인)
    int index = 0;        // 손가락 안에서 몇 번째 영상인지 ("첫 영상", "지정 순번" 규칙에 사용)
    fs::path path;
};

// 파일 이름에서 손가락과 순번을 알아내는 규칙
enum class NamingScheme {
    Auto,               // SubjectUnderscore를 먼저 시도하고 안 되면 FolderPerSubject
    SubjectUnderscore,  // <손가락>_<순번>.<확장자>   (FVC: 101_1.tif)
    FolderPerSubject,   // <손가락 폴더>/<아무 이름>.<확장자>  (순번 = 폴더 안 정렬 순서)
};

class Database {
public:
    // root 폴더를 읽는다. 쓸 수 있는 영상이 없으면 DatabaseError.
    void scan(const fs::path& root, NamingScheme scheme);

    // [const 멤버 함수] 객체를 바꾸지 않는 조회 함수
    const fs::path& root() const { return m_root; }
    const std::vector<Sample>& samples() const { return m_samples; }
    const Sample& sample(int index) const { return m_samples[static_cast<size_t>(index)]; }
    const std::vector<std::string>& subjects() const { return m_subjects; }
    const std::vector<int>& samplesOf(const std::string& subject) const;  // 순번 순서의 영상 번호들
    int findSample(const std::string& id) const;                          // 없으면 -1
    NamingScheme scheme() const { return m_scheme; }
    std::string schemeName() const;
    std::string summary() const;  // "80 images, 10 subjects x 8 impressions"

    // 같은 영상이 다른 이름(또는 다른 파일 형식)으로 들어 있는지 찾기 위해 화소의 해시를 계산한다.
    // 앞의 영상과 화소가 같은 영상의 수를 돌려준다.
    size_t computeContentHashes();
    bool sameContent(int a, int b) const;
    std::vector<std::vector<int>> duplicateGroups() const;  // 내용이 같은 영상 묶음 (2장 이상)

    static std::string pixelHash(const fs::path& path);  // 파일 형식과 상관없이 화소가 같으면 같은 값

private:
    bool scanUnderscoreNames(const std::vector<fs::path>& files);
    bool scanSubjectFolders(std::map<std::string, std::vector<fs::path>>& folders);
    void buildIndex();

    fs::path m_root;
    NamingScheme m_scheme = NamingScheme::Auto;
    std::vector<Sample> m_samples;
    std::vector<std::string> m_subjects;
    std::map<std::string, std::vector<int>> m_bySubject;
    std::map<std::string, int> m_byId;
    std::vector<std::string> m_hashes;
};

}  // namespace fpe
