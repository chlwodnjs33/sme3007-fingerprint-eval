// CSV 파일 쓰기/읽기 도구 함수 (로그, 시험 계획, 결과 데이터).
//
// [연산자 오버로딩] 클래스는 각자의 파일에 있다.
//   CsvLine  : operator<< 로 칸을 하나씩 붙인다.      line << "KISA_Enroll" << id << ret;   CsvLine.h
//   CsvRow   : operator[] 로 열 이름으로 값을 꺼낸다.  row["status"]                        CsvRow.h
#pragma once
#include <string>
#include <vector>

#include "eval/CsvLine.h"
#include "eval/CsvRow.h"
#include "eval/Util.h"

namespace fpe {

std::string csvEscape(const std::string& field);             // 쉼표·따옴표가 있으면 "..." 로 감싼다
std::vector<std::string> csvSplit(const std::string& line);  // 따옴표를 고려해 한 줄을 칸으로 나눈다

// 머리글이 있는 CSV 파일 전체를 읽는다. (파일이 없으면 FileError)
std::vector<CsvRow> readCsvTable(const fs::path& file);

}  // namespace fpe
