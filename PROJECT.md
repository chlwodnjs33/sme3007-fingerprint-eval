# 프로젝트 정리: 지문인식 DLL과 성능 평가 프로그램

SME3007 고급객체지향프로그래밍 팀 프로젝트(팀1)의 현재 상태를 한 문서로 정리한 것이다. 빌드 명령은
[README.md](README.md), 클래스 설계는 [algo/DESIGN.md](algo/DESIGN.md)와 [eval/DESIGN.md](eval/DESIGN.md)를 본다.

기준일: 2026-12-05 · 기준 명세: `01. 프로젝트(202602SME3007)_ver3.pdf`

## 1. 한눈에 보기

| 제출물 | 배점 | 상태 | 대표 수치 |
|---|---|---|---|
| 지문인식 DLL (`FpAlgo.dll`) | 20% | 완료 (32·64비트) | FVC DB 3개 평균 EER **4.24%**, FTE 0% |
| 평가 프로그램 (`FpEval.exe`) | 70% | 완료, 마무리 중 | 단위 테스트 1,270개 통과 |
| 설치 파일 (`FpEval-Setup-1.0.0.exe`) | 평가 프로그램 3점에 포함 | 완료 (15MB) | 설치·재설치·제거 확인 |
| 발표 (최대 25분) | 10% | 준비 중 | 13주차 중간 발표 완료 |

- 사용 언어는 C++20이고, 외부 라이브러리는 GUI용 Qt 6.8.3(LGPL, 동적 링크) 하나만 쓴다.
- 지표, 그래프(SVG·PDF·EMF), Word(docx·zip), TIFF·BMP 읽기, SHA-256은 직접 구현했다.
- 개발 도구는 Visual Studio 2022(MSVC), CMake, Inno Setup 6이다.

## 2. 지문인식 알고리즘 (DLL)

K-NBTC 규격 함수 3개(`KISA_Enroll`, `KISA_Attempt`, `KISA_Compare`)를 내보낸다. 딥러닝 없이 고전적인 영상처리와
특징점(minutiae) 매칭을 쓴다.

### 2.1 iType과 영상 크기

| iType | DB | 영상 크기 |
|---|---|---|
| 1 | FVC2000 DB3 | 448×478 |
| 2 | FVC2002 DB3 | 300×300 |
| 3 | FVC2004 DB1 | 640×480 |

명세 6쪽 표를 따른다. 호환을 위해 K-NBTC 센서 종류 5, 7, 8, 9도 받는다.

### 2.2 템플릿 만들기 (Enroll / Attempt)

1. 배경 분리: 블록별 밝기 변화로 지문 영역만 남긴다.
2. 정규화: 밝기와 대비를 맞춘다.
3. 방향장 계산: 블록마다 융선 방향을 구한다.
4. Gabor 필터 2회: 융선 방향에 맞춘 필터로 끊긴 융선을 잇고 잡티를 지운다. 첫 결과에서 방향을 다시 구해 한 번 더 건다.
5. 이진화와 세선화(Zhang–Suen): 융선을 1픽셀 두께 선으로 만든다.
6. 특징점 추출(Crossing Number): 끝점과 분기점을 찾는다.
7. 가짜 특징점 제거: 테두리, 너무 가까운 점, 흐린 영역의 점을 버린다. 최대 120개를 남기고, 3개 미만이면 등록 실패로 처리한다.
8. 템플릿 저장: 특징점, 블록 방향장, 절반 크기 융선 영상을 바이트로 묶는다.

### 2.3 비교하기 (Compare)

| 점수 | 방법 | 가중치 |
|---|---|---|
| MCC (Minutia Cylinder-Code) | 특징점마다 주변 분포를 원통형 코드로 만들어 비교 (LSS-R) | 0.5 |
| 전역 짝짓기 | 회전·이동으로 맞춘 뒤 겹치는 특징점 쌍의 비율 | 0.2 |
| 방향장 유사도 | 맞춘 자리에서 블록 방향이 얼마나 같은지 | 0.15 |
| 융선 영상 상관 (NCC) | 맞춘 자리에서 강화된 융선 영상끼리의 상관 | 0.15 |

- 정렬은 MCC로 찾은 후보 30개를 모두 해 보고 가장 좋은 것을 고른다.
- FVC2004(iType 3)는 피부가 많이 늘어난 DB라서 TPS(thin-plate spline) 탄성 정렬로 다시 채점한다.
- A→B와 B→A를 평균하고, `1 − exp(−s / 0.3)`로 0~1에 맞춘 뒤 소수 셋째 자리로 반올림한다.

### 2.4 성능

각 DB 80장(손가락 10개 × 8장)에서 가능한 모든 순서쌍을 비교했다. 세 DB를 합쳐 18,960번이다. EER은 명세 8쪽 정의를 따른다.
값은 제출하는 MSVC 32비트 DLL을 평가 프로그램(FpEvalCli, `--preset all`)으로 잰 것이다.

| DB | EER |
|---|---|
| FVC2000 DB3 | 4.72% |
| FVC2002 DB3 | 1.58% |
| FVC2004 DB1 | 6.43% |
| **평균** | **4.24%** |

- `experiments/results.csv`의 v14-profile 값(4.70 / 1.58 / 6.39, 평균 4.22%)은 MinGW로 빌드한 실험용 DLL의 값이다. 컴파일러의 부동소수 반올림 차이로 조금 다르다. 발표와 제출물에는 위 표의 값을 쓴다.

- 평가 프로그램의 기본 FVC 프로토콜(타인 비교 45회)로 FVC2002를 재면 2.18%가 나온다. 비교 조합이 달라서다.
- 등록은 32비트 기준 한 장에 약 0.7초 걸린다.
- 남은 오류의 약 55%는 흐리거나 건조한 영상에서, 나머지는 피부가 심하게 늘어난 영상에서 나온다.
- 효과가 없어서 뺀 시도: Hough 정렬 후보, 학습한 점수 결합 가중치, 품질 기반 점수 보정, 느슨한 지문 영역.

## 3. 평가 프로그램 (FpEval)

어느 팀의 KISA 규격 DLL이든 테스트 DB로 등록·비교를 자동 실행하고, 명세 지표와 그래프·리포트를 만든다.
DLL을 별도 프로세스에서 실행하기 때문에, DLL이 죽거나 멈춰도 평가 프로그램은 계속 돈다.

### 3.1 구조

```
FpEval.exe (Qt GUI)      FpEvalCli.exe (명령줄)
        └───────────┬───────────┘
                    ▼
     evalcore (평가 엔진 라이브러리)
     DB 읽기 · 시험 계획 · 병렬 실행 · 지표 · 그래프 · 리포트
                    │ 이름 있는 파이프
                    ▼
     AlgoHost32.exe / AlgoHost64.exe (워커마다 1개)
     충돌 · 시간초과 · 버퍼 넘침 감지
                    ▼
     평가 대상 DLL (KISA_Enroll / KISA_Attempt / KISA_Compare)
```

GUI 화면은 5단계다: 1 시험 설정 → 2 시험 규칙 → 3 실행 → 4 결과 → 5 리포트.

### 3.2 평가 기준(명세 13쪽)별 구현 내용

최종 발표에서 보여주지 않은 항목은 0점이라서, 항목마다 무엇을 보여줄지 정리했다.

| 평가 항목 | 배점 | 구현 내용 |
|---|---|---|
| GUI 및 시험 환경 설정 | 8 | DLL·DB 폴더·결과 폴더 선택, 첫 영상 미리보기, DLL 32/64비트와 내보낸 함수 자동 검사, 등록·본인·타인 규칙과 프리셋(FVC, 모든 쌍, K-NBTC), 리포트 항목 선택 |
| 성능 평가 기능 완성도 | 12 | 등록 규칙 4종(전체, 첫 장, 지정 순번, 무작위 k장), 본인 비교 4종, 타인 비교 4종(전체, 지정 순번(첫 장 포함), 무작위 k개, 안 함), 템플릿 저장 |
| 평가 공정성 및 재현성 | 8 | 실행 순서 무작위화, seed 고정 시 같은 계획 재현, 계획 저장·불러오기, 자기 자신 비교 제외, 형식이 달라도 화소가 같은 영상 제외 |
| 오류 감지 및 안정성 | 8 | 충돌·시간초과·프로세스 종료·버퍼 넘침(보호 영역)·점수 범위와 소수 자리 위반 감지, 워커 자동 재시작, 강제 종료 버튼, 오류 DLL 10종으로 검증 |
| 병렬 평가 및 부분 평가 | 6 | 동시 실행 프로세스 수 선택, 실행 순번 구간 평가, 비교쌍 파일 평가, 실패한 호출만 재실행 |
| 성능 평가 지표 산출 정확성 | 10 | FTE, FTA, REJ(본인·타인), FMR, FNMR, EER(명세 수식, 보간 선택), EER*, ZeroFMR, ZeroFNMR, FMR100, FMR1000, 처리 시간, 템플릿 크기. 손으로 계산한 값과 비교하는 단위 테스트 |
| 성능 리포트 생성 | 8 | HTML과 Word(docx) 리포트, DET·ROC·점수 분포·FMR/FNMR 그래프 4종을 SVG·PDF·EMF로 별도 저장, 적용 수식 부록, 오류 목록 |
| 객체지향 설계 | 7 | 클래스 하나당 파일 하나, 바뀌는 부분은 추상 클래스와 파생 클래스로 분리 (4장) |
| 설치 및 배포 완성도 | 3 | Inno Setup 설치 파일, 관리자 권한 없이 설치 가능, Qt·VC++ 런타임 포함, 모든 실행 파일에 버전 정보, 라이선스 고지 |

명세 3쪽의 "알고리즘 생성물 저장 폴더 선택"은 ver3에서 빠졌지만, 템플릿 저장 기능은 추가 기능으로 남겨 두었다.

## 4. 객체지향 설계

### 4.1 주요 상속 구조

| 기반 클래스 | 파생 클래스 | 쓰는 곳 |
|---|---|---|
| `Chart` (추상) | `DetChart`, `ScoreDistributionChart`, `ErrorRateChart`, `RocChart` | `ReportGenerator` |
| `Canvas` (인터페이스) | `SvgCanvas`, `PdfCanvas`, `EmfCanvas` | `Chart`가 여기에 그림 |
| `ReportWriter` (추상) | `HtmlReportWriter`, `DocxReportWriter` | `ReportGenerator` |
| `ImageReader` (인터페이스) | `TiffReader`, `BmpReader`, `PgmReader`, `RawReader` | `Database` |
| `EnrollRule`, `GenuineRule`, `ImpostorRule` (추상) | 규칙마다 4개 (`EnrollAll`, `GenuineAllUnordered`, `ImpostorRandom` …) | `PlanGenerator` |
| `EerEstimator` (추상) | `FvcEerEstimator` → `InterpolatedEerEstimator` | `MetricsCalculator` |
| `CallRecord` | `ExtractRecord`, `CompareRecord` | `Evaluation` |
| `EvalError` (예외) | `FileError`, `ImageError`, `DatabaseError`, `PlanError`, `AlgorithmError`, `ReportError` | 전체 |
| `AlignmentMap` (인터페이스, DLL) | `RigidAlignmentMap`, `ElasticAlignmentMap` | `Matcher` |

### 4.2 수업 개념과 코드 위치

| 수업 개념 | 대표 코드 |
|---|---|
| 캡슐화 | `AppState`, `Image<T>`: 멤버는 private(`m_` 접두사), 읽기는 const 함수 |
| 가상 함수·동적 바인딩 | `ImageReader*`로 `read()`, `EerEstimator*`로 `estimate()` |
| 추상 클래스·인터페이스 | `Canvas`, `ImageReader`, `AlignmentMap` (순수 가상 함수 + 가상 소멸자) |
| 템플릿 메서드 패턴 | `Chart::draw()`가 공통 순서를 정하고 `drawPlot()`만 파생 클래스가 구현 |
| static 팩토리 | `Chart::create`, `ImageReader::create`, `EnrollRule::create` (`unique_ptr` 반환) |
| 예외 처리 | `EvalError` 계층과 종류별 catch, DLL에서는 예외를 KISA 오류 코드로 변환 |
| 소멸자와 RAII | `GuardedBuffer`, `PipeChannel`, `CancelToken`, `TemporaryFolder`, 복사는 `= delete` |
| 연산자 오버로딩 | `CsvLine <<`, `MessageReader >>`, `IniFile[]`, `Image<T>(x, y)`, `Accumulator +=` |
| 클래스·함수 템플릿 | `Image<T>`, `Accumulator<T>`, `Rng::shuffle<T>`, `readAt<T>()` |
| 멤버 포인터 | `ParamTable` (`float Params::*`) |
| friend, static 멤버 | `Evaluation` ↔ `EvaluationSession`, `AlgoWorker::s_pipeCounter` |
| 구조적 예외 처리(SEH) | `host/SafeCall.cpp`의 `__try / __except` |

전체 대응표는 [eval/DESIGN.md](eval/DESIGN.md) 3장과 [algo/DESIGN.md](algo/DESIGN.md) 3장에 있다.

## 5. 검증

| 검증 | 내용 | 결과 |
|---|---|---|
| 단위 테스트 (`evaltests.exe`) | 지표(손 계산 값), 시험 규칙과 재현성, 파일 형식, 예외, 다형성 | 1,270개 통과 |
| 리팩토링 전후 비교 | 같은 입력 18가지로 계획·로그·지표·그래프를 바이트 단위 비교 | 동일 |
| 알고리즘 리팩토링 | 18,960개 비교 점수 비교 | 동일 |
| 오류 DLL 10종 | 충돌, 응답 없음, 종료, 실패 반환, 범위 밖 점수, 소수 자리 초과, 버퍼 넘침 3종, 정상 | 모두 감지·기록 |
| 수업 샘플 DLL | `IndustryAlgorithm.zip`의 DLL | 정상 평가 |
| 다른 팀 DLL | 64비트, 딥러닝 라이브러리 포함 | 정상 평가, 소수 셋째 자리 초과 점수를 자동으로 잡아냄 |
| 설치 파일 | 설치 → 실행 → 재설치 → 제거 | 남는 파일·레지스트리 없음 |
| 팀원 리뷰 2회 | 중복 영상 판정, 빈 영상 등록, 샘플 DLL 점수, 재실행 혼합, 비교 0건 지표 등 | 모두 수정 |

## 6. 폴더 구조

| 경로 | 내용 |
|---|---|
| `algo/` | 지문 알고리즘과 KISA DLL 래퍼 |
| `eval/core/` | 평가 엔진 `evalcore` |
| `eval/host/` | `AlgoHost32.exe` / `AlgoHost64.exe` |
| `eval/gui/` | Qt GUI `FpEval.exe` |
| `eval/cli/` | 명령줄 `FpEvalCli.exe` |
| `eval/tests/` | 단위 테스트, 오류 DLL(`dummy_algo.cpp`) |
| `bench/` | 알고리즘 실험 도구 (`fpbench`, `fpviz`, `fpcheck`) |
| `installer/` | Inno Setup 스크립트, 빌드 스크립트, 라이선스 고지 |
| `experiments/` | 실험 결과 기록 |
| `docs/`, `data/` | 수업 자료와 FVC DB (재배포 불가라 저장소에서 제외) |

## 7. 남은 일 (15주차 최종 발표까지)

- [ ] 최종 발표 자료(ppt): 25분 구성, 3.2절 평가 항목 9개를 하나씩 보여주기
- [ ] 개발 환경과 AI 활용 설명 (명세 14쪽, 상세 설명 필수)
- [ ] 참조 문헌과 코드 목록 (8장 초안)
- [ ] 팀원 역할과 기여도 (합계 100%)
- [ ] 개발 도구가 없는 시연용 PC에서 설치부터 리포트 열기까지 시험
- [ ] 사용자 설명서
- [ ] 백신(V3)이 설치 파일을 잘못 잡는지 확인
- [ ] 제출물(소스, DLL·EXE, ppt)이 발표·시연 내용과 같은지 최종 확인

## 8. 참조 문헌 (초안)

- L. Hong, Y. Wan, A. K. Jain, "Fingerprint Image Enhancement: Algorithm and Performance Evaluation," IEEE TPAMI, 1998. (Gabor 강화)
- T. Y. Zhang, C. Y. Suen, "A Fast Parallel Algorithm for Thinning Digital Patterns," Communications of the ACM, 1984. (세선화)
- R. Cappelli, M. Ferrara, D. Maltoni, "Minutia Cylinder-Code: A New Representation and Matching Technique for Fingerprint Recognition," IEEE TPAMI, 2010. (MCC, LSS-R)
- A. M. Bazen, S. H. Gerez, "Fingerprint Matching by Thin-Plate Spline Modelling of Elastic Deformations," Pattern Recognition, 2003. (TPS 탄성 정렬)
- D. Maio et al., "FVC2000: Fingerprint Verification Competition," IEEE TPAMI, 2002. (EER 추정 방식)
- D. Maltoni et al., *Handbook of Fingerprint Recognition*, Springer. (Crossing Number, 방향장)
- 한국인터넷진흥원, 「생체인식시스템 시험·인증 안내서」(2025.11), 26~29쪽. (DLL 함수 규격)
- Qt 6.8.3 (LGPL v3), Inno Setup 6.

서지 정보는 발표 자료에 넣기 전에 원문과 한 번 더 대조한다.
