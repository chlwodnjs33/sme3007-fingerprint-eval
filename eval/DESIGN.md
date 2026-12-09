# 평가 프로그램 설계 문서

지문인식 알고리즘 평가 프로그램(FpEval)의 클래스 구조와, 수업에서 배운 C++ 객체지향 기능이 코드의 어디에
쓰였는지 정리한 문서이다. 발표와 코드 설명에 쓴다.

## 1. 전체 구조

```
 ┌─────────────────────┐   ┌─────────────────────┐
 │ FpEval.exe (Qt GUI) │   │ FpEvalCli.exe (CLI) │      화면 / 명령줄
 └──────────┬──────────┘   └──────────┬──────────┘
            └────────────┬────────────┘
                         ▼
 ┌──────────────────────────────────────────────┐
 │ evalcore (평가 엔진 라이브러리)                  │
 │  Database · PlanGenerator · Evaluation        │
 │  MetricsCalculator · Chart · ReportGenerator  │
 └──────────────────────┬───────────────────────┘
                        │ 이름 있는 파이프 (Protocol.h)
                        ▼
 ┌──────────────────────────────────────────────┐
 │ AlgoHost32.exe / AlgoHost64.exe (워커마다 1개)  │  ← 알고리즘이 죽거나 멈춰도
 │  AlgorithmHost · GuardedBuffer · SafeCall      │    이 프로세스만 정리된다
 └──────────────────────┬───────────────────────┘
                        ▼
              평가 대상 지문인식 DLL (KISA_Enroll / KISA_Attempt / KISA_Compare)
```

평가 한 번의 흐름

1. `Database::scan` 이 테스트 DB 폴더를 읽는다.
2. `PlanGenerator` 가 시험 규칙(`PlanRules`)으로 시험 계획(`Plan`)을 만든다.
3. `Evaluation::run` 이 워커(`AlgoWorker`) N개로 템플릿 추출과 비교를 병렬 실행하고 로그를 남긴다.
4. `MetricsCalculator` 가 명세의 지표(FTE, FMR, FNMR, EER …)를 계산한다.
5. `ReportGenerator` 가 그래프(`Chart`)와 리포트(`ReportWriter`)를 만든다.

## 2. 클래스 목록

**파일 규칙**: 동작이 있는 클래스는 하나당 파일 하나(`클래스이름.h` / `클래스이름.cpp`)에 둔다. 데이터만 담는
구조체와 enum(`Metrics`, `Plan`, `RunConfig` …)은 그것을 쓰는 쪽과 같은 헤더에 둔다. `Errors.h`, `Csv.h`,
`Protocol.h` 는 관련 클래스 헤더를 한 번에 포함하는 묶음 헤더이고 클래스를 직접 정의하지 않는다.
짧은 파생 클래스(시험 규칙들)는 멤버 함수를 헤더 안에 정의하고 .cpp 를 두지 않는다.

| 영역 | 클래스 (파일 = 클래스 이름) | 하는 일 |
|---|---|---|
| 기본 도구 | `EvalError` → `FileError` / `ImageError` / `DatabaseError` / `PlanError` / `AlgorithmError` / `ReportError` (묶음 `Errors.h`) | 예외 클래스 |
| | `CsvLine`, `CsvRow` (+ 도구 함수 `Csv.h`) | CSV 쓰기/읽기 |
| | `IniFile` | run.ini 읽기/쓰기 |
| | `Sha256` | 파일 해시 (DLL 식별, 같은 영상 찾기) |
| | `DllFile` | DLL의 32/64비트 여부와 내보낸 함수 검사 |
| | `Accumulator<T>` | 평균·최대 통계 (클래스 템플릿) |
| | `MessageTranslator` → `PatternTranslator` → `KoreanMessageTranslator` | 영어 오류 메시지를 화면·리포트용 한국어로 (로그는 영어 그대로) |
| | `TextMarkup` | `N_{G}` 아래첨자 표기를 HTML(`<sub>`) / Word / 일반 글자로 |
| | `StatusCounts` | 함수별·상태별 호출 수 (화면과 리포트가 같은 집계를 씀) |
| DB와 계획 | `GrayImage`, `SensorProfile`, `loadImage` (Image) | 영상과 센서 정보 |
| | `ImageReader` → `TiffReader` / `BmpReader` / `PgmReader` / `RawReader` | 영상 형식별 읽기 |
| | `ByteReader` | 리틀/빅 엔디언 정수 읽기 (TIFF, BMP가 함께 씀) |
| | `Database`, `Sample` | 테스트 DB |
| | `Rng` | 재현 가능한 난수 |
| | `Plan`, `Comparison`, `PlanRules` | 시험 계획과 규칙 |
| | `EnrollRule` → `EnrollAll` / `EnrollFirst` / `EnrollSelected` / `EnrollRandom` | 등록 규칙 |
| | `GenuineRule` → `GenuineNone` / `GenuineAllOrdered` / `GenuineAllUnordered` / `GenuineRandom` | 본인 비교 규칙 |
| | `ImpostorRule` → `ImpostorNone` / `ImpostorAll` / `ImpostorSelectedImpression` / `ImpostorRandom` | 타인 비교 규칙 |
| | `PlanGenerator` | 규칙으로 계획 만들기 |
| | `PlanFile` | 계획 저장/불러오기 |
| 실행 | `CallRecord` → `ExtractRecord` / `CompareRecord` | 호출 한 번의 기록 |
| | `CancelToken` | 중단 신호 |
| | `AlgoWorker` (+ 내부 `HostConnection`) | 알고리즘 프로세스 하나와 통신 |
| | `MessageWriter`, `MessageReader`, `ByteView` (묶음 `Protocol.h`: 상수와 enum) | 통신 메시지 |
| | `RunConfig`, `RunResult`, `Progress` (RunResult) | 평가 설정과 결과 |
| | `RunLogger`, `LogFile` | 로그 파일 |
| | `RunFolder` | 결과 폴더, 지난 평가 불러오기 |
| | `Evaluation` (+ 내부 `EvaluationSession`) | 평가 실행 |
| 지표 | `Metrics` 등 자료 구조 | 지표 값 |
| | `EerEstimator` → `FvcEerEstimator` → `InterpolatedEerEstimator` | EER 계산 방법 (수식 선택) |
| | `MetricsCalculator` | 지표 계산 |
| | `RunStats` | 시간·템플릿 크기 통계 |
| 그래프 | `Canvas` → `SvgCanvas` / `PdfCanvas` / `EmfCanvas` | 그림 파일 형식 |
| | `Chart` → `DetChart` / `ScoreDistributionChart` / `ErrorRateChart` / `RocChart` | 그래프 4종 |
| | `LogScale` | 로그 눈금 좌표 변환 (함수 객체) |
| 리포트 | `ReportDocument` | 리포트 내용 (문서 모델: 제목, 요약 카드, 문단, 표, 그래프) |
| | `ReportBuilder` | 결과로 리포트 내용 채우기 (번역기 `MessageTranslator&` 를 받는다) |
| | `ReportWriter` → `HtmlReportWriter` / `DocxReportWriter` | 리포트 파일 형식 |
| | `ZipWriter` | docx 묶음 |
| | `ReportGenerator` | 리포트 만들기 전체 흐름 |
| 호스트 | `AlgorithmHost`, `PipeChannel`, `GuardedBuffer`, `SafeCall` | DLL 격리 실행 |
| GUI | `AppState` | 단계 사이에 공유하는 상태 (시그널로 변경 알림) |
| | `MainWindow`, `StepList`, `StepDelegate` | 메인 창과 왼쪽 단계 표시 (완료·진행 중·잠김) |
| | `StepPage` → `SetupPage` / `RulesPage` / `RunPage` / `ResultsPage` / `ReportPage` | 다섯 단계 화면 (제목·설명·버튼을 가상 함수로 알려 줌) |
| | `EvaluationThread`, `DatabaseLoader` | 평가 실행, DB 읽기·해시 계산 (작업 스레드) |
| | `Theme`, `Icons`, `TextFormat` | 디자인 토큰(색·글자 크기·여백·모서리)과 QSS(`resources/theme.qss`), Pretendard 글꼴, 밝은 팔레트, SVG 아이콘, 글자 서식 (static 멤버만 있는 클래스) |
| | `PageHeader`, `PageFooter` | 문서 맨 위(단계 · 제목 · 설명 한 줄)와 맨 아래(상태 한 줄 · 이전 / 다음) |
| | `Card`, `StatusLabel`, `FieldHint` (← `StatusLabel`), `MetricTile`, `EmptyState`, `MetricOptionsBox`, `PathEdit`, `ChartView` | 공통 위젯 (구획, 상태 글, 지표 칸, 빈 상태 안내 …) |
| | `ScreenshotTour` | `--screenshot`: 빈 상태 · 검증 실패 · 정상 · 오류 감지 화면을 자동으로 찍기 |
| CLI | `CommandLine`, `UsageError` | 명령줄 해석 |

### 주요 상속 구조

```mermaid
classDiagram
    class Canvas { <<interface>> +line() +polyline() +fillRect() +text() }
    Canvas <|-- SvgCanvas
    Canvas <|-- PdfCanvas
    Canvas <|-- EmfCanvas

    class Chart { <<abstract>> +draw(Canvas&) #drawPlot()* #title()* }
    Chart <|-- DetChart
    Chart <|-- ScoreDistributionChart
    Chart <|-- ErrorRateChart
    Chart <|-- RocChart
    Chart ..> Canvas : 그린다

    class ReportWriter { <<abstract>> +write(doc, file)* }
    ReportWriter <|-- HtmlReportWriter
    ReportWriter <|-- DocxReportWriter
    HtmlReportWriter ..> Chart
    DocxReportWriter ..> Chart

    class EerEstimator { <<abstract>> +estimate(curve)* }
    EerEstimator <|-- FvcEerEstimator
    FvcEerEstimator <|-- InterpolatedEerEstimator
    MetricsCalculator o-- EerEstimator

    class ImageReader { <<interface>> +read(bytes)* }
    ImageReader <|-- TiffReader
    ImageReader <|-- BmpReader
    ImageReader <|-- PgmReader
    ImageReader <|-- RawReader

    class EnrollRule { <<abstract>> +select()* }
    class GenuineRule { <<abstract>> +select()* }
    class ImpostorRule { <<abstract>> +select()* }
    EnrollRule <|-- EnrollAll
    EnrollRule <|-- EnrollFirst
    EnrollRule <|-- EnrollSelected
    EnrollRule <|-- EnrollRandom
    GenuineRule <|-- GenuineNone
    GenuineRule <|-- GenuineAllOrdered
    GenuineRule <|-- GenuineAllUnordered
    GenuineRule <|-- GenuineRandom
    ImpostorRule <|-- ImpostorNone
    ImpostorRule <|-- ImpostorAll
    ImpostorRule <|-- ImpostorSelectedImpression
    ImpostorRule <|-- ImpostorRandom
    PlanGenerator o-- EnrollRule
    PlanGenerator o-- GenuineRule
    PlanGenerator o-- ImpostorRule

    class MessageTranslator { <<interface>> +translate(message)* }
    MessageTranslator <|-- PatternTranslator
    PatternTranslator <|-- KoreanMessageTranslator
    ReportBuilder ..> MessageTranslator : 번역

    class CallRecord { status, ret, message, detail, ... }
    CallRecord <|-- ExtractRecord
    CallRecord <|-- CompareRecord

    class EvalError
    EvalError <|-- FileError
    EvalError <|-- ImageError
    EvalError <|-- DatabaseError
    EvalError <|-- PlanError
    EvalError <|-- AlgorithmError
    EvalError <|-- ReportError
```

## 3. 수업 내용이 쓰인 곳

코드 주석에도 `[가상 함수]`, `[연산자 오버로딩]` 처럼 표시해 두었다.

| 수업 주제 | 코드 위치 | 설명 |
|---|---|---|
| **네임스페이스** | 모든 엔진 코드 `namespace fpe`, 통신 `fpe::proto`, 파일 안 도구 함수는 이름 없는 네임스페이스, `namespace fs = std::filesystem` | 이름 충돌 방지, 파일 밖으로 숨기기, 별칭 |
| **enum class** | `CallStatus`, `NamingScheme`, `PlanRules::Enroll` 등 | 정수와 섞이지 않는 열거형 |
| **inline 함수** | `QtConvert.h` 의 `qs()`, `Sha256.cpp` 의 `rotateRight()` | 짧은 함수 |
| **함수 오버로딩 / 기본 인자** | `ZipWriter::add` (문자열/바이트), `CsvLine::operator<<` 여러 형, `Chart::toSvg(width = 640, height = 480)` | |
| **참조와 const 참조** | 큰 객체는 모두 `const T&` 로 받음 (`Database::scan(const fs::path&, …)`), 참조 멤버 `PlanGenerator::m_db` | 불필요한 복사 방지 |
| **클래스와 캡슐화** | `AppState` (모든 값이 private, 읽기는 const 접근 함수, 쓰기는 set 함수), `Database`, `AlgoWorker` 등 대부분의 클래스. 데이터만 담는 `Plan`, `Metrics`, `CallRecord` 는 구조체 | 값 검사·시그널을 set 함수가 함께 처리 |
| **m_ 접두사** | 모든 클래스의 멤버 변수 (`m_db`, `m_workers` …), static 멤버는 `s_` | 지역 변수와 구분 |
| **생성자 초기화 목록** | `PlanGenerator`, `EvaluationSession`, `AlgoWorker`, `Chart` 생성자 | 참조 멤버·const 멤버 초기화 |
| **소멸자 (자원 해제)** | `CancelToken` (이벤트 핸들), `GuardedBuffer` (가상 메모리), `PipeChannel`, `EmfCanvas`, `AlgorithmHost` (DLL) | RAII |
| **복사 금지 (delete 함수)** | `CancelToken`, `AlgoWorker`, `GuardedBuffer`, `EmfCanvas`, `PipeChannel`, `TemporaryFolder`; 객체가 필요 없는 `PlanFile() = delete` | 핸들을 두 객체가 함께 닫는 문제 방지 |
| **explicit 생성자** | `Rng(uint64_t)`, `DllFile(path)`, `MetricsCalculator(options)`, 예외 클래스들 | 암시적 변환 방지 |
| **const 멤버 함수** | 조회 함수 전부 (`Database::samples() const`, `Plan::genuineCount() const` …) | |
| **static 멤버 함수** | `SensorProfile::all/find`, `PlanFile::save/load`, `Sha256::ofFile`, `RunFolder::load`, 팩토리 `EnrollRule::create`, `Chart::create`, `EerEstimator::create`, `ImageReader::create` | 객체 없이 호출 |
| **static 멤버 변수** | `AlgoWorker::s_pipeCounter` (모든 워커가 공유하는 파이프 번호), `static constexpr` 상수 `Chart::kInk` 등 그래프 색·글자 크기 | |
| **static 멤버만 있는 클래스** | `TextMarkup`, `Theme`, `Icons`, `TextFormat` | 상태가 없는 도구 함수 모음 |
| **static 지역 변수** | `evaluatorJob()` 의 Job 핸들, `crc32()` 의 표 | 처음 한 번만 초기화 |
| **friend 클래스** | `Evaluation` 이 `EvaluationSession` 을 friend로 지정 | 실행 담당 클래스가 설정 멤버를 직접 읽음 |
| **상속** | `CallRecord` → `ExtractRecord` / `CompareRecord` (공통 정보 한 번만), 예외 계층, Qt 위젯 상속 | 중복 제거 |
| **protected** | `ImpostorRule::otherSubjects()`, `EerEstimator::exactAt()`, `Chart` 의 그리기 도구(`haloText`, `drawFmrAxis`, `legendLine` …)와 색 상수, `Chart::m_metrics`, `ReportWriter::m_style` | 파생 클래스들이 함께 쓰는 멤버를 기반 클래스에 한 번만 둔다 |
| **기반 클래스 함수 호출** | `InterpolatedEerEstimator::estimate` 가 교차점이 없으면 `FvcEerEstimator::estimate()` 호출 | |
| **기반 클래스 생성자 상속** | `using Chart::Chart;`, `using ReportWriter::ReportWriter;` | |
| **가상 함수 / 동적 바인딩** | `loadImage` 는 `ImageReader*` 로 형식별 `read()` 호출, `MetricsCalculator` 는 `EerEstimator*` 로 수식 호출, `ReportGenerator` 는 `ReportWriter` 목록을 차례로 호출, `ReportBuilder` 는 `const MessageTranslator&` 로 번역 | 호출하는 쪽은 실제 종류를 몰라도 됨 |
| **순수 가상 함수 / 추상 클래스** | `Chart::drawPlot()`, `EnrollRule::select()`, `ReportWriter::write()`, `StepPage::title()` | |
| **인터페이스 클래스** | `Canvas`, `ImageReader`, `MessageTranslator` (데이터 멤버 없음 + 순수 가상 함수 + 가상 소멸자) | 강의 07의 설계 규칙 그대로 |
| **가상 소멸자** | 모든 다형적 기반 클래스 (`virtual ~Canvas() = default;` …) | 기반 포인터로 지워도 안전 |
| **override / final** | 모든 재정의에 `override`, 더 이상 상속하지 않는 클래스는 `final` | |
| **템플릿 메서드 패턴** | `Chart::draw()` 가 공통 순서(내용 → 제목·테두리 → 축 이름)를 정하고 내용만 파생 클래스가 그림. `MainWindow::buildDocument()` 가 화면 틀(머리말 → 내용 → 이전/다음)을 정하고 글과 버튼은 `StepPage` 파생 클래스가 채움 | |
| **연산자 오버로딩 `<<` `>>`** | `CsvLine << 값`, `MessageWriter << 값`, `MessageReader >> 값`, `std::ostream << CallStatus` | 스트림처럼 쓰기 |
| **연산자 오버로딩 `[]`** | `IniFile::operator[]` (const 버전은 읽기, 비const 버전은 쓰기), `CsvRow::operator[]` (열 이름) | |
| **연산자 오버로딩 `()`** | `LogScale` 함수 객체 (그래프 로그 눈금 변환) | |
| **연산자 오버로딩 `+=`** | `Accumulator::operator+=` | |
| **형 변환 연산자** | `explicit MessageReader::operator bool()` → `if (!reader)` | |
| **함수 템플릿** | `DllFile.cpp` 의 `readAt<T>()`, `StatusCounts::describeWith<CountOf>()` (함수 하나 또는 전체 집계를 같은 코드로 글로 만듦) | 자료형별 코드를 한 번만 작성 |
| **클래스 템플릿** | `Accumulator<T>` (`Accumulator<double>` 시간, `Accumulator<int>` 크기) | |
| **멤버 함수 템플릿** | `Rng::shuffle<T>(std::vector<T>&)` | |
| **예외 처리** | `Errors.h` 의 `EvalError` 계층, `throw` (`Database::scan`, `PlanFile::load`, `loadImage`, `AlgoWorker::start` …), 종류별 `catch` (`cli/main.cpp` 는 파생 클래스를 먼저 잡음), 다른 예외로 바꿔 던지기 (`loadImage` 의 FileError → ImageError), 스레드 밖으로 새지 않게 잡기 (`EvaluationThread::run`) | 알고리즘 호출 실패는 예외가 아닌 "결과"(CallRecord 상태)로 기록 |
| **RAII + 예외 안전** | `TemporaryFolder` (docx 임시 폴더를 소멸자에서 삭제), 소멸자는 예외를 던지지 않음 (`EmfCanvas`) | 중간에 예외가 나도 정리됨 |
| **구조적 예외 처리 (SEH)** | `host/SafeCall.cpp` 의 `__try / __except` | C++ 예외로는 못 잡는 메모리 접근 위반 처리 |
| **STL** | `vector`, `map`, `set`, `string`, `unique_ptr`/`shared_ptr`, `thread`/`mutex`/`atomic`, `function`, `sort`/`lower_bound`/`remove_if`, `filesystem` | |
| **동적 할당과 스마트 포인터** | `std::unique_ptr<Chart> Chart::create(...)`, `std::make_shared<Plan>` | delete를 직접 쓰지 않음 |

## 4. 검증

- 단위 테스트 `evaltests.exe`: 지표(손으로 계산한 값), 시험 규칙과 재현성, 파일 형식(CSV, INI, ZIP, 통신 메시지),
  예외(잘못된 DB/계획/영상), 다형성(`dynamic_cast` 로 팩토리가 만든 객체 종류 확인), 아래첨자 표기, 상태 집계,
  그래프 출력(색·점선·눈금 글자) 등 1,333개 검사.
- 리팩토링 전후 비교: 같은 입력(FVC DB, 오작동 DLL 10종, 부분 평가, 계획 재현, 재수행, 리포트 다시 만들기 등 18가지)으로
  실행해 시험 계획·로그·지표·그래프 파일이 리팩토링 전과 바이트 단위로 같음을 확인했다. 클래스를 파일별로 나눌 때도
  같은 비교로 출력이 바뀌지 않았음을 확인했다 (그래프는 의도한 디자인 변경만 다름).
