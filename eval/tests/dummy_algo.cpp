// 평가 프로그램의 오류 감지 기능을 시험하기 위해 일부러 잘못 동작하는 KISA 규격 지문인식 DLL.
// 다음 중 하나를 정의해서 빌드한다: DUMMY_OK, DUMMY_CRASH, DUMMY_HANG, DUMMY_EXIT, DUMMY_FAIL, DUMMY_BADSCORE,
// DUMMY_PRECISION, DUMMY_OVERFLOW, DUMMY_GUARD, DUMMY_OVERREAD.
//
// 매칭은 작지만 실제로 동작한다: 템플릿은 영상을 16x16 블록 평균으로 줄인 썸네일이고, 점수는 두 썸네일의
// 정규화 상관계수를 [0,1]로 옮긴 값이다. 잘못된 동작은 입력의 해시값으로 정해지므로 결정적이다
// (호출 순서나 프로세스가 달라도 언제나 같은 영상에서 같은 오류가 난다).
//
// KISA 규격이 C 함수(extern "C")를 요구하므로 이 파일은 C 스타일로 작성했다.
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define KISADLL extern "C" __declspec(dllexport)

namespace {
constexpr int kThumb = 16, kTplSize = 4 + kThumb * kThumb;

bool sizeOf(int iType, int& w, int& h) {
    switch (iType) {
        case 1: w = 448, h = 478; return true;
        case 2: w = 300, h = 300; return true;
        case 3: w = 640, h = 480; return true;
        case 5: w = 280, h = 320; return true;
        case 7: w = 292, h = 525; return true;
        case 8: w = 248, h = 292; return true;
        case 9: w = 288, h = 320; return true;
    }
    return false;
}

uint32_t hash(const unsigned char* p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i += 7) h = (h ^ p[i]) * 16777619u;
    return h;
}

void setMsg(char* m, const char* t) { std::snprintf(m, 256, "%s", t); }

int extract(int iType, unsigned char* img, unsigned char* out, int* size, int* code, char* msg) {
    int w, h;
    if (!img || !out || !size) return 0;
    if (!sizeOf(iType, w, h)) {
        *code = 2;
        setMsg(msg, "unknown iType");
        return 0;
    }
    const uint32_t hv = hash(img, size_t(w) * h);
    (void)hv;
#if defined(DUMMY_CRASH)
    if (hv % 11 == 0) *reinterpret_cast<volatile int*>(nullptr) = 1;  // 메모리 접근 위반
#elif defined(DUMMY_EXIT)
    if (hv % 13 == 0) ExitProcess(77);  // 프로세스를 스스로 끝냄
#elif defined(DUMMY_FAIL)
    if (hv % 9 == 0) {
        *code = 42;
        setMsg(msg, "too few minutiae (dummy failure)");
        return 0;
    }
#elif defined(DUMMY_SLOWEXTRACT)
    Sleep(50);
#endif
    std::memcpy(out, "DMY1", 4);
    for (int by = 0; by < kThumb; ++by)
        for (int bx = 0; bx < kThumb; ++bx) {
            long s = 0;
            int n = 0;
            for (int y = by * h / kThumb; y < (by + 1) * h / kThumb; y += 2)
                for (int x = bx * w / kThumb; x < (bx + 1) * w / kThumb; x += 2) s += img[y * w + x], ++n;
            out[4 + by * kThumb + bx] = static_cast<unsigned char>(n ? s / n : 0);
        }
    *size = kTplSize;
#if defined(DUMMY_OVERFLOW)
    if (hv % 7 == 0) out[kTplSize + 10] = 0x55;  // 알려 준 템플릿 크기 뒤에 쓴다
#elif defined(DUMMY_GUARD)
    if (hv % 17 == 0) out[1000000 + 3] = 0x55;  // 1,000,000바이트 출력 버퍼 밖에 쓴다
#endif
    *code = 0;
    setMsg(msg, "OK");
    return 1;
}
}  // namespace

KISADLL int KISA_Enroll(int iType, unsigned char* pImage, unsigned char* pEnroll, int* piEnrollSize, int* piErrorCode,
                        char arErrorMessage[256]) {
    return extract(iType, pImage, pEnroll, piEnrollSize, piErrorCode, arErrorMessage);
}

KISADLL int KISA_Attempt(int iType, unsigned char* pImage, unsigned char* pAttempt, int* piAttemptSize, int* piErrorCode,
                         char arErrorMessage[256]) {
    return extract(iType, pImage, pAttempt, piAttemptSize, piErrorCode, arErrorMessage);
}

KISADLL int KISA_Compare(unsigned char* pEnroll, unsigned char* pAttempt, double* pdScore, int* piErrorCode,
                         char arErrorMessage[256]) {
    if (std::memcmp(pEnroll, "DMY1", 4) != 0 || std::memcmp(pAttempt, "DMY1", 4) != 0) {
        *piErrorCode = 5;
        setMsg(arErrorMessage, "bad template");
        return 0;
    }
    const unsigned char* a = pEnroll + 4;
    const unsigned char* b = pAttempt + 4;
    double ma = 0, mb = 0;
    for (int i = 0; i < kThumb * kThumb; ++i) ma += a[i], mb += b[i];
    ma /= kThumb * kThumb, mb /= kThumb * kThumb;
    double sab = 0, saa = 0, sbb = 0;
    for (int i = 0; i < kThumb * kThumb; ++i) sab += (a[i] - ma) * (b[i] - mb), saa += (a[i] - ma) * (a[i] - ma), sbb += (b[i] - mb) * (b[i] - mb);
    double r = (saa > 0 && sbb > 0) ? sab / std::sqrt(saa * sbb) : 0;
    double score = std::round((r + 1) / 2 * 1000.0) / 1000.0;
    const uint32_t hv = hash(pEnroll, kTplSize) ^ (hash(pAttempt, kTplSize) * 31u);
    (void)hv;
#if defined(DUMMY_HANG)
    if (hv % 97 == 0) for (volatile int spin = 0;; ++spin) {}  // 무한 루프 (응답 없음)
#elif defined(DUMMY_BADSCORE)
    if (hv % 23 == 0) score = 1.5;  // [0,1] 범위 밖 점수
#elif defined(DUMMY_PRECISION)
    if (hv % 19 == 0) score += 0.0004;  // 소수 넷째 자리 점수
#elif defined(DUMMY_OVERREAD)
    if (hv % 29 == 0) {
        volatile unsigned char sink = pEnroll[kTplSize + 4096];  // 템플릿 끝을 넘어 읽는다
        (void)sink;
    }
#elif defined(DUMMY_CRASH)
    if (hv % 101 == 0) std::abort();  // 프로세스 비정상 종료
#endif
    *pdScore = score;
    *piErrorCode = 0;
    setMsg(arErrorMessage, "OK");
    return 1;
}
