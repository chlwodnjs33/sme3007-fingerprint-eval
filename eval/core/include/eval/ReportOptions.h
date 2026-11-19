// 리포트 설정: 넣을 항목(명세: "성능 리포트 항목 선택, 항목별 on/off"), 파일 형식, 저장 폴더.
#pragma once
#include <string>
#include <vector>

#include "eval/Util.h"

namespace fpe {

struct ReportItems {
    bool overview = true;  // 알고리즘 / DB / 규칙 / 환경
    bool fte = true, fta = true, rej = true;
    bool eer = true, eerStar = true;
    bool zeroFmr = true, zeroFnmr = true, fmr100 = true, fmr1000 = true;
    bool enrollTime = true, matchTime = true, templateSize = true;
    bool counts = true;   // N_G, N_G,EF ... 표
    bool verdict = true;  // K-NBTC 기준 판정 (EER <= 1 %, FTE/FTA < 5 %)
    bool det = true, distribution = true, errorRates = true, roc = true;
    bool failures = true;  // 오류 통계와 목록
    bool formulas = true;  // 부록: 적용 수식
};

struct ReportOptions {
    bool html = true, docx = true;
    bool figures = true;  // 그래프를 SVG + PDF + EMF로 따로 저장. HTML/Word를 만들면 이 값과 상관없이 저장한다
                          // (명세: 리포트에 포함된 그래프는 벡터 형식으로 별도 저장)
    bool dataCsv = true;  // 오류 곡선과 지표를 CSV로
    ReportItems items;
    std::string title = "지문인식 알고리즘 성능 평가 리포트";
    std::string databaseLabel;  // 그래프 제목에 붙일 DB 이름 (기본: DB 폴더 이름)
    int histogramBins = 100;
    size_t maxFailureRows = 200;
    fs::path dir;  // 기본: <run>/report
};

// 만들어진 파일 목록
struct ReportFiles {
    fs::path html, docx;
    std::vector<fs::path> figures, data, all;
};

}  // namespace fpe
