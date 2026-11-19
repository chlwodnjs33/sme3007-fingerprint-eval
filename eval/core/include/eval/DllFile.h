// 알고리즘 DLL 파일 검사: PE 헤더를 직접 읽어 32/64비트 여부와 내보낸(export) 함수 이름을 알아낸다.
// DLL을 실제로 로드하지 않으므로, 잘못된 DLL이 평가 프로그램을 망가뜨릴 수 없다.
#pragma once
#include <string>
#include <vector>

#include "eval/Util.h"

namespace fpe {

class DllFile {
public:
    explicit DllFile(const fs::path& path);  // 읽을 수 없거나 x86/x64 PE가 아니면 AlgorithmError

    const fs::path& path() const { return m_path; }
    int pointerBits() const { return m_bits; }  // 32 또는 64
    const std::vector<std::string>& exports() const { return m_exports; }

    // __stdcall 장식 이름(_KISA_Enroll@24, KISA_Enroll@24)으로 내보낸 함수도 같은 함수로 인정한다.
    bool hasExport(const std::string& name) const;
    std::vector<std::string> missingKisaFunctions() const;  // KISA 필수 함수 중 없는 것

    static const std::vector<std::string>& kisaFunctions();  // KISA_Enroll, KISA_Attempt, KISA_Compare

private:
    void readExports(const std::vector<uint8_t>& bytes, uint32_t peOffset);

    fs::path m_path;
    int m_bits = 0;
    std::vector<std::string> m_exports;
};

}  // namespace fpe
