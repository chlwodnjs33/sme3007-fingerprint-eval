#include "eval/PlanFile.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

#include "eval/Csv.h"
#include "eval/Errors.h"

namespace fpe {

void PlanFile::save(const Plan& plan, const Database& db, const fs::path& file) {
    std::ostringstream o;
    o << "# fpeval plan v1\n";
    o << "# database," << csvEscape(toUtf8(db.root())) << "\n";
    o << "# rules," << csvEscape(plan.rulesText) << "\n";
    o << "# seed," << plan.seed << "\n";
    o << "# enroll_order";
    for (int i : plan.enrollSamples) o << ',' << csvEscape(db.sample(i).id);
    o << "\n# probe_order";
    for (int i : plan.probeSamples) o << ',' << csvEscape(db.sample(i).id);
    o << "\nkind,enroll,probe\n";
    for (const Comparison& c : plan.comparisons)
        o << (c.genuine ? 'G' : 'I') << ',' << csvEscape(db.sample(c.enroll).id) << ',' << csvEscape(db.sample(c.probe).id) << '\n';
    writeTextFile(file, o.str());
}

namespace {
// 두 목록이 (순서와 관계없이) 같은 영상들로 이루어졌는지
bool sameSet(std::vector<int> a, std::vector<int> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}
}  // namespace

Plan PlanFile::load(const Database& db, const fs::path& file, bool reshuffle, uint64_t seed) {
    std::ifstream in(file, std::ios::binary);
    if (!in) throw PlanError("cannot open " + toUtf8(file));

    Plan plan;
    plan.source = "loaded: " + toUtf8(file.filename());
    std::vector<int> enrollOrder, probeOrder;  // 파일에 저장된 템플릿 추출 순서
    bool seedInFile = false;                   // "# seed" 줄이 있으면 저장한 계획(실행 순서까지 재현)
    int kindColumn = -1, enrollColumn = 0, probeColumn = 1, lineNo = 0;
    bool headerSeen = false;
    std::set<std::pair<int, int>> seen;
    auto error = [&](const std::string& why) { return PlanError(toUtf8(file.filename()) + ":" + std::to_string(lineNo) + ": " + why); };
    auto findSample = [&](const std::string& id) {
        const int s = db.findSample(trim(id));
        if (s < 0) throw error("unknown sample '" + id + "'");
        return s;
    };

    for (std::string line; std::getline(in, line);) {
        ++lineNo;
        if (lineNo == 1 && line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);  // BOM
        line = trim(line);
        if (line.empty()) continue;
        const std::vector<std::string> cols = csvSplit(line);

        // "# 키,값..." 줄: 계획 정보
        if (line[0] == '#') {
            const std::string key = trim(cols[0].substr(1));
            if (key == "rules" && cols.size() > 1) {
                plan.rulesText = cols[1];
            } else if (key == "seed" && cols.size() > 1) {
                try {
                    plan.seed = std::stoull(cols[1]);
                    seedInFile = true;
                } catch (const std::exception&) {  // stoull은 숫자가 아니면 std::invalid_argument를 던진다
                    throw error("invalid seed '" + cols[1] + "'");
                }
            } else if (key == "enroll_order" || key == "probe_order") {
                for (size_t i = 1; i < cols.size(); ++i) (key == "enroll_order" ? enrollOrder : probeOrder).push_back(findSample(cols[i]));
            }
            continue;
        }

        // 첫 데이터 줄이 머리글(enroll, probe, kind)인지 확인
        if (!headerSeen) {
            headerSeen = true;
            std::vector<std::string> names;
            for (const std::string& c : cols) names.push_back(toLower(trim(c)));
            auto column = [&](const char* name) {
                auto it = std::find(names.begin(), names.end(), name);
                return it == names.end() ? -1 : static_cast<int>(it - names.begin());
            };
            if (column("enroll") >= 0 && column("probe") >= 0) {
                enrollColumn = column("enroll");
                probeColumn = column("probe");
                kindColumn = column("kind");
                continue;
            }
            // 머리글이 없으면 "enroll,probe" 쌍 목록
        }

        if (static_cast<int>(cols.size()) <= std::max(enrollColumn, probeColumn)) throw error("expected enroll,probe columns");
        const int e = findSample(cols[enrollColumn]);
        const int p = findSample(cols[probeColumn]);
        if (e == p) throw error("an image cannot be compared with itself (" + cols[enrollColumn] + ")");
        if (db.sameContent(e, p)) {  // 이름만 다른 같은 영상
            ++plan.excludedIdentical;
            continue;
        }
        const bool genuine = db.sample(e).subject == db.sample(p).subject;
        if (kindColumn >= 0 && kindColumn < static_cast<int>(cols.size())) {
            const std::string kind = toLower(trim(cols[kindColumn]));
            if ((kind == "g" || kind == "genuine") != genuine) throw error("kind '" + cols[kindColumn] + "' contradicts the subjects");
        }
        if (!seen.insert({e, p}).second) continue;  // 중복 쌍
        plan.comparisons.push_back({e, p, genuine});
    }
    if (plan.comparisons.empty()) throw PlanError("no comparisons in " + toUtf8(file));

    // 저장한 계획(seed 줄이 있음)은 실행 순서를 그대로 재현한다.
    // seed 줄이 없는 비교쌍 목록은 파일에 적힌 순서(예: 정렬된 순서)가 알고리즘에 그대로 드러나지 않도록
    // 항상 seed로 섞는다 (명세 4쪽: 알고리즘이 유추할 수 있는 규칙 차단, 비교 순서 무작위).
    const bool shuffle = reshuffle || !seedInFile;
    if (shuffle) plan.seed = seed;
    Rng rng(plan.seed);
    if (shuffle) rng.shuffle(plan.comparisons);
    plan.collectTemplates(db.samples().size(), shuffle, rng);
    // 저장된 추출 순서가 필요한 템플릿과 정확히 같으면 그 순서를 그대로 쓴다 (재현)
    if (!shuffle && sameSet(enrollOrder, plan.enrollSamples)) plan.enrollSamples = enrollOrder;
    if (!shuffle && sameSet(probeOrder, plan.probeSamples)) plan.probeSamples = probeOrder;
    if (plan.rulesText.empty()) plan.rulesText = "pair list; order=shuffled; seed=" + std::to_string(plan.seed);
    return plan;
}

}  // namespace fpe
