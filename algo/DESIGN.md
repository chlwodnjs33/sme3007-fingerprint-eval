# 지문인식 알고리즘 설계 문서

K-NBTC(KISA) 규격 지문인식 DLL(`FpAlgo.dll`)의 처리 흐름, 클래스 구조, 수업 내용이 쓰인 곳을 정리한 문서이다.
평가 프로그램 쪽은 [eval/DESIGN.md](../eval/DESIGN.md)를 본다.

## 1. 처리 흐름

```
KISA_Enroll / KISA_Attempt (KisaApi.cpp)
  └ FeatureExtractor::extract ─ ExtractionPipeline
       정규화 → 방향 추정 → 지문 영역 분리 → 융선 간격 → Gabor 강화(2회, GaborFilterBank)
       → 이진화·세선화 → 특징점 검출·거짓 특징점 제거(MinutiaDetector)
       → 특징점이 3개 미만이면 지문이 아닌 영상으로 보고 ExtractError (KISA 등록 실패, FTE)
       → 블록 방향장, 축소 융선 영상
  └ FingerprintTemplate::toBytes  → 템플릿 바이트 (형식 v3)

KISA_Compare (KisaApi.cpp)
  └ FingerprintTemplate::fromBytes (형식이 틀리면 TemplateFormatError)
  └ PreparedTemplate  : 특징점마다 MCC 실린더를 미리 만든다
  └ Matcher::compare  : A→B, B→A 평균
       1) MCC 국소 유사도 + LSS-R 이완
       2) 정렬 후보(MCC 상위 대응 쌍) → 특징점 짝짓기(MinutiaPairing)
          (Hough 투표 후보도 구현돼 있지만 실험에서 효과가 없어 기본값 houghPeaks=0 으로 꺼 둠)
       3) 방향장 유사도, 4) 융선 상관 (SimilarityScores, AlignmentMap으로 강체/탄성 정렬 모두 지원)
       FVC2004 DB1(iType 3)은 탄성(ThinPlateSpline) 정렬로 2)~4)를 다시 계산
       → 가중 결합 → 1 - exp(-s / tau) → 소수 셋째 자리 반올림
```

## 2. 클래스와 파일

| 파일 (`include/fp/` 는 공개, `src/` 는 내부) | 클래스 | 하는 일 |
|---|---|---|
| `fp/Geometry.h` | `Point2`, `angleDiff()`, `convexHull()` | 기하 도구 |
| `fp/FingerprintTemplate.h` | `Minutia`, `FingerprintTemplate`, `TemplateFormatError` | 특징과 템플릿 바이트 형식 |
| `fp/Params.h` | `Params`, `ParamTable`, `SensorProfile` | 매개변수(이름으로 설정), 센서 정보 |
| `fp/FeatureExtractor.h` | `FeatureExtractor`, `ExtractError`, `ExtractStats`, `ExtractDebug` | 영상 → 템플릿 |
| `fp/PreparedTemplate.h` | `PreparedTemplate` | MCC 실린더 등 매칭 준비 |
| `fp/Matcher.h` | `Matcher` | 두 템플릿 비교 |
| `src/Image.h` | `Image<T>` (`FloatImage`, `ByteImage`) | 영상 클래스 템플릿 |
| `src/ImageProcessing.h` | `fp::imaging` 함수들 | 흐림, 미분, 형태학, 세선화, 거리 변환 |
| `src/GaborFilterBank.h` | `GaborFilterBank` | 방향별 Gabor 커널 |
| `src/MinutiaDetector.h` | `MinutiaDetector` | 특징점 검출과 거짓 특징점 제거 |
| `src/Alignment.h` | `RigidTransform`, `ThinPlateSpline`, `AlignmentMap` → `RigidAlignmentMap` / `ElasticAlignmentMap` | 정렬 |
| `src/MinutiaPairing.h` | `MinutiaPairing`, `PairResult` | 특징점 짝짓기, Hough 정렬 후보(기본 꺼짐) |
| `src/SimilarityScores.h` | `orientationSimilarity()`, `ridgeSimilarity()` | 정렬 후 전역 유사도 |
| `src/Matcher.cpp` | (내부) `OneWayMatch` | 한 방향 매칭의 단계별 계산 |
| `src/FeatureExtractor.cpp` | (내부) `ExtractionPipeline` | 추출 단계별 계산 |
| `src/KisaApi.cpp` | — | DLL 내보내기 함수 3개 |

## 3. 수업 내용이 쓰인 곳

| 수업 주제 | 코드 위치 |
|---|---|
| 클래스, 캡슐화, `m_` 접두사 | `Image<T>`(화소 배열은 private), `GaborFilterBank`, `MinutiaDetector`, `Matcher` 등 |
| 생성자 초기화 목록, 참조 멤버 | `ExtractionPipeline`, `OneWayMatch`(비교할 두 템플릿을 참조로 가짐) |
| explicit 생성자 | `FeatureExtractor`, `Matcher`, `RigidAlignmentMap`, 예외 클래스 |
| const 멤버 함수 | 조회·계산 함수 대부분 (`Matcher::compare() const` …) |
| static 멤버 함수 / 객체 없는 클래스 | `ParamTable::set`, `SensorProfile::find`, `FingerprintTemplate::fromBytes`, `MinutiaPairing`(`= delete` 생성자) |
| static 지역 변수 | `ParamTable::defaults()`, 매개변수 표 |
| 상속, 가상 함수, 인터페이스 | `AlignmentMap` (순수 가상 함수 + 가상 소멸자) → `RigidAlignmentMap`, `ElasticAlignmentMap`: 방향장·융선 점수 함수가 하나의 코드로 두 정렬을 모두 처리 |
| final | 더 상속하지 않는 정렬 클래스 |
| 연산자 오버로딩 `()` `[]` | `Image<T>`: `img(x, y)` 로 2차원, `img[i]` 로 1차원 접근 |
| 클래스 템플릿 | `Image<T>` (`Image<float>`, `Image<uint8_t>`) |
| 멤버 함수 템플릿 | `ElasticAlignmentMap` 생성자가 어떤 변환 함수(람다)든 받는다 |
| 멤버 포인터 | `ParamTable`: `float Params::*` 로 이름 → 매개변수 멤버 표 |
| 예외 처리 | `ExtractError`, `TemplateFormatError` 를 던지고 `KisaApi.cpp` 에서 종류별로 잡아 KISA 오류 코드로 바꾼다 (C 함수 밖으로 예외가 나가지 않게) |
| 중첩 네임스페이스 / 이름 없는 네임스페이스 | `fp::imaging`, 파일 안 도구 함수 |
| inline 함수 | `angleDiff()`, `sigmoid()` |

## 4. 검증 (리팩토링 전후)

- 3개 DB 전체 순서쌍(18,960 비교)에서 DLL이 내보내는 점수(소수 셋째 자리)가 리팩토링 전과 **모두 같다**.
  EER, FMR100, FMR1000, ZeroFMR도 모든 DB에서 같다 (평균 EER 4.242 %).
- 빠른 부동소수점 옵션(`/fp:fast`)을 끄고 빌드하면 반올림 전 점수 18,960개(17자리)와 추출 통계가
  리팩토링 전과 **비트 단위까지 같다**. 즉 계산 내용은 그대로이고, 제품 빌드(`/fp:fast`)에서 생기는
  1e-7 수준의 차이는 컴파일러가 덧셈 순서를 바꾼 데서 온다 (240장 중 5장의 템플릿에서 축소 융선 영상 1바이트 차이).
- `dllcheck` (KISA 함수 호출, 잘못된 입력 처리) 전부 통과.
