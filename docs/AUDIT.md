# FpEval 점검 보고서 (1단계 점검 + 2단계 조치 결과)

- 점검일: 2026-12-05 (1단계 점검), 같은 날 2단계 조치 완료
- 읽는 법: 1~6절은 1단계 점검 당시의 기록이다 (파일:줄은 점검 당시 기준). 조치 결과는 7절 "조치" 열과 8절에 있고,
  1절의 "시연 방법" 열은 2단계 완료 후 화면 기준으로 고쳐 두었다.
- 대상: 커밋 `0602228` (main). 32·64비트 빌드는 이 커밋 소스보다 새것이며, `evaltests.exe`는 두 빌드 모두 **1270 통과 / 0 실패**.
- 기준: `01. 프로젝트(202602SME3007)_ver3.pdf` 3~14쪽. 판정 기준은 KISA 안내서(25.11월) 15~16쪽.
- 방법
  - 코드를 직접 읽고 파일:줄을 근거로 적었다. PROJECT.md 내용은 근거로 쓰지 않았다.
  - GUI는 캡처 모드로 5단계를 실제로 실행했다 (FVC2002, 우리 32비트 DLL).
  - FpEvalCli로 3개 DB 전체 조합을 평가했다.
  - 비정상 DLL 8종을 실행했다.
  - Word 리포트는 Word로, HTML 리포트는 Edge 인쇄로 PDF를 만들어 쪽별로 확인했다.
- 증거 파일 위치 (임시 폴더): `C:\Users\dydwn\AppData\Local\Temp\claude\550348701c15204c\826c7bdf-2ec8-4f97-92eb-43caa6db03cd\scratchpad\audit\`
  - `cap_before\`: GUI 화면 7장
  - `fig_before\`: 그래프 4종
  - `report_before\`: Word·HTML 리포트의 PDF와 쪽 이미지
  - `all\`: 3개 DB 전체 조합 평가 결과
  - `dummy\`: 비정상 DLL 평가 결과
  - 2단계 후: `cap_after\` (GUI 7장), `fig_after\` (그래프 4종), `report_after\` (HTML 리포트 인쇄 PDF와 쪽 이미지, report.html, report.docx)

> 13쪽: "최종 발표에서 제시되지 않는 평가항목은 0점으로 처리". 그래서 아래 표에는 항목마다 시연 방법을 함께 적었다.

---

## 1. 평가 항목별 점검표 (명세 13쪽, 70점)

> "구현 위치", "충족 여부", "부족한 점"은 1단계 점검 당시 기준이다. "부족한 점"의 조치는 7절, "시연 방법"은 2단계 완료 후 화면 기준이다.

| 평가 항목 | 배점 | 명세 요구사항 (원문 근거) | 구현 위치 (파일:줄) | 충족 여부 | 부족한 점 | 시연 방법 (어느 화면에서 무엇을 클릭) |
|---|---|---|---|---|---|---|
| GUI 및 시험 환경 설정 | 8 | 3쪽: "알고리즘파일 선택 (DLL)", "테스트용 DB 폴더 선택", "등록용 지문 결정 규칙 선택", "본인비교 조합 결정 규칙 선택", "타인비교 조합 결정 규칙 선택", "성능 리포트 항목 선택", "평가 프로그램 생성물 저장 폴더 선택(로그 저장 폴더, 결과 리포트 저장 폴더 등)" | DLL 선택 `eval/gui/SetupPage.cpp:20-28`, 검사(비트·KISA 함수·SHA-256) `eval/gui/AppState.cpp:27-57`<br>DB 선택 `SetupPage.cpp:31-54`, `AppState.cpp:59-98`<br>저장 폴더 `SetupPage.cpp:57-71`<br>규칙 `eval/gui/RulesPage.cpp:39-62`<br>리포트 항목 `eval/gui/ReportPage.cpp:30-55` | **충족** (기능)<br>**부분** (사용성) | ① 한·영 혼용: "Enroll/Attempt 제한 시간", "Compare 제한 시간", "seed", 재수행 체크박스 TIMEOUT/CRASH/…, DB 요약 "80 images, 10 subjects x 8 impressions"<br>② 단계 진행 표시 없음: 사이드바는 번호 목록뿐이고 완료 표시가 없음<br>③ 설정 화면 DLL 카드에 빈 공간이 큼. 경로 구분자가 `/`와 `\`로 섞임<br>④ 등록 줄의 비활성 입력칸 "1", "k = 1"이 무엇인지 표시 없음<br>⑤ 시작 창 크기가 1280×820으로 고정 (`MainWindow.cpp:66`). 1366×768 이하 프로젝터에서는 아래가 잘릴 수 있음 | **1 시험 설정**: DLL "찾아보기…" → `algorithm\FpAlgo.dll` → 초록 확인 줄(32비트 · KISA 함수 3개 · SHA-256)<br>DB "찾아보기…" → `FVC2002_DB3_B` → 영상 수·센서 종류(iType) 자동 선택과 영상 미리보기 (DB는 작업 스레드에서 읽어 화면이 멈추지 않음)<br>저장 폴더 3개 (알고리즘 생성물 · 평가 로그 · 결과 리포트)<br>왼쪽 단계 표시에 ✓와 한 줄 요약이 생기는 것 확인 (Ctrl+1~5로 이동, 실행 중에는 다른 단계 잠김)<br>**2 시험 규칙**: "규칙 묶음" 변경 → 오른쪽 시험 계획 요약이 바뀜. 쓰지 않는 입력칸은 숨겨짐<br>창을 작게 줄이면 페이지가 스크롤로 바뀜 (작은 프로젝터 대비) |
| 성능 평가 기능 완성도 | 12 | 5쪽: "등록: 1장의 이미지에 의한 등록 템플릿 생성", "본인비교: 다양한 비교 조합 지원 (예, 모든 조합, random 몇 개 등)", "타인비교: 다양한 비교 조합 지원 (예, 모든 조합, 첫 1개, 선택된 순번만, random 몇 개 등)", "성능 리포트 항목 선택(항목별 on/off, 특정 항목은 적용 수식 선택 등)"<br>7·9쪽 리포트 항목 | 1장 등록 `eval/core/src/Evaluation.cpp:264-300` (extractOne)<br>비교 `Evaluation.cpp:333-360`<br>본인 규칙 4종 `RulesPage.cpp:48-49`, 타인 규칙 5종 `RulesPage.cpp:54-55`, 규칙 클래스 `eval/core/include/eval/SelectionRules.h`<br>항목 on/off `ReportPage.cpp:30-55`<br>수식 선택(EER 방법, FTA 처리) `eval/gui/ResultsPage.cpp:44-52`<br>7·9쪽 전 항목 `eval/core/src/ReportBuilder.cpp:42-82` | **충족** | ① 수식 선택이 **결과 화면에만** 있음. 리포트 화면에는 지금 어떤 수식이 적용되는지 보이지 않음 (명세는 "리포트 항목 선택"에서 수식 선택)<br>② FTE 행 비고에 원인별 횟수(FAIL/TIMEOUT/CRASH, 7쪽 "횟수도 기입")가 없음. 원인별 횟수는 리포트 4장 상태표에만 있음 | **2 시험 규칙**: 본인 "등록당 무작위 k개", 타인 "지정 순번끼리" → 계획 요약의 건수 변화<br>**4 결과**: "성능 지표" 카드의 "EER 계산"을 "FMR · FNMR 교차점 선형 보간"으로 바꿈 → 표와 위쪽 EER 카드가 함께 바뀜<br>**5 리포트**: "적용 수식" 카드에 같은 선택이 보임 (두 화면이 설정을 공유) → "리포트 항목"에서 체크 해제 → "리포트 만들기" → 해당 항목이 빠지고 부록에 "이 리포트의 선택" 줄<br>FTE 행 비고의 원인별 횟수 (`dummy_fail.dll` 평가에서 "실패 반환 N") |
| 평가 공정성 및 재현성 | 8 | 4쪽: "알고리즘이 유추할 수 있는 규칙 차단(지문비교 순서 무작위 적용 등)", "비교 대상에 동일 이미지가 포함되면 안됨(예, 등록된 이미지와 동일 이미지로 비교)"<br>5쪽: "Random 조합의 등록이나 비교의 경우, 그 순서가 재현 가능하도록 저장과 불러오기 가능해야 함" | 비교 순서 섞기 `eval/core/src/PlanGenerator.cpp:25`<br>추출(등록·인식) 순서 섞기 `Evaluation.cpp:226-227`<br>자기 비교 제외 `PlanGenerator.cpp:61`<br>내용이 같은 영상 제외 `PlanGenerator.cpp:62-65`, 화소 해시 `eval/core/src/Database.cpp:130-150`, 쌍 목록 `eval/core/src/PlanFile.cpp:101-104`<br>seed·순서 저장 `PlanFile.cpp:15-23`, 불러오기 `PlanFile.cpp:38-125`<br>seed를 리포트에 기록 `ReportBuilder.cpp:106`, DLL SHA-256 기록 `ReportBuilder.cpp:100` | **부분** | ① **GUI에서 seed 줄이 없는 비교쌍 목록을 불러오면 파일 순서 그대로 실행됨.** `AppState.cpp:121`이 `PlanFile::load`를 기본값 `reshuffle=false`(`PlanFile.h:21`)로 부름. 그래서 정렬된 쌍 목록이면 비교 순서가 무작위가 아님 (4쪽 위반 소지). 추출 순서는 섞임<br>② seed가 실행·결과 화면에 보이지 않음. 이벤트 로그의 영어 한 줄(`seed=20261118`)에만 있음 | **2 시험 규칙**: "실행 순서 무작위화" → 시드 확인 → "계획 저장…" → "새 시드"를 누르면 순서가 바뀜 → "계획 · 비교쌍 목록 불러오기…"로 저장 파일을 열면 같은 순서로 돌아옴<br>설치 폴더 `examples\pairs_example.csv` (시드 줄 없는 목록)를 불러오면 시드로 섞여 실행됨 (계획 요약의 "실행 순서" 줄)<br>**3 실행 · 4 결과**: 준비 줄과 결과 머리줄에 시드. 리포트 개요에도 시드와 DLL SHA-256<br>"내용이 같은 영상끼리의 비교 N건 제외" 문구 (같은 영상을 다른 이름으로 복사한 DB로 시연) |
| 오류 감지 및 안정성 | 8 | 4쪽: "알고리즘 오류 감지(timeout, crash, 알고리즘 출력과 동작 불일치 상황 등)", "알고리즘 강제 종료 가능해야 함" | 별도 프로세스(AlgoHost32/64) `eval/core/src/AlgoWorker.cpp:153` (start)<br>시간 초과와 강제 종료 `AlgoWorker.cpp:232-269`, `:136-142`<br>충돌 감지(SEH) `eval/host/SafeCall.cpp:27-38`<br>버퍼 넘침 감지(보호 페이지) `eval/host/GuardedBuffer.cpp:11-31`<br>출력 불일치(MISMATCH) `AlgoWorker.cpp:43`, 점수 소수 자리 `Evaluation.cpp:362-372`, `eval/core/include/eval/Protocol.h:50`<br>프로세스 자동 재시작 `Evaluation.cpp:414-425`<br>강제 종료 버튼 `eval/gui/RunPage.cpp:57-59, 267-272`<br>오류 건만 재수행 `RunPage.cpp:86-106, 215-250`, `Evaluation.cpp:239-262` | **충족** (기능)<br>**부분** (보여주기) | ① **강제 종료 버튼이 비활성일 때도 활성처럼 보임.** `eval/gui/main.cpp:39`의 `QPushButton#danger`에 `:disabled` 규칙이 없어서 일반 `:disabled` 규칙을 덮어씀 (캡처 `3_run_ready.png`, `3_run_done.png`)<br>② 오류 상세와 이벤트 로그가 영어 ("no result within 3000 ms; process killed" 등, 코어의 `throw` 48곳과 `detail` 13곳)<br>③ 결과 화면 머리줄에 오류 요약이 없음. "오류 목록" 탭에 들어가야 보임 | 설치 폴더 `testdll\`의 DLL 사용<br>`dummy_hang.dll` → **3 실행** → "평가 시작" → 진행 중 "강제 종료" (대기 중에는 회색 비활성, 실행 중에만 빨간색) → "중단됨"<br>`dummy_crash.dll` → 실행 → 카운터 "충돌 N"과 실행 카드 아래 오류 요약 줄 → **4 결과** "호출 오류" 카드와 "오류 목록 (N)" 탭, 필터 "충돌"<br>`dummy_precision.dll` → "출력 불일치" → "점수 검증"을 "소수 셋째 자리로 반올림해 사용"으로 바꾸면 사라짐<br>"오류 건만 재수행" 카드 → "선택한 오류 재수행"<br>오류 상세와 이벤트 로그는 화면에서 한국어, 로그 파일(`logs\`)은 영어 원문 그대로 |
| 병렬 평가 및 부분 평가 | 6 | 4쪽: "병렬 성능 평가 가능해야 함(동시 수행 개수 선택)", "부분 성능 평가 가능해야 함(예, 파일에 나열된 matching쌍들에 대한 matching 시험)" | 동시 수행 개수 `RunPage.cpp:25-28`<br>워커 스레드와 워커별 프로세스 `Evaluation.cpp:428-443`<br>쌍 목록 파일 `RulesPage.cpp:104-105` → `AppState.cpp:119-125` → `PlanFile.cpp:38-125` (머리글 없는 `enroll,probe` 형식 지원)<br>순번 범위 `RulesPage.cpp:123-141`, `eval/core/src/Plan.cpp:30-49` | **충족** | ① 시연용 비교쌍 예시 파일이 설치본에 없음 (`build-installer/stage/docs`)<br>② 병렬의 효과(1개 대비 속도)를 보여줄 장치가 없음. "호출/초"만 표시됨<br>③ 위 공정성 ①과 같은 문제: 불러온 쌍 목록은 순서를 섞지 않음 | **3 실행**: "병렬 수행" 1 → 시작 → "초당 N회 호출" 확인 → 16으로 바꿔 다시 실행 → 초당 호출 수와 "실행 중 프로세스 16" 비교<br>**2 시험 규칙**: "부분 평가 (실행 순번 범위)" 체크 → 101 ~ 200 → 계획이 100건<br>"계획 · 비교쌍 목록 불러오기…" → 설치 폴더 `examples\pairs_example.csv` (10쌍) → 실행<br>명령줄: `FpEvalCli … --plan examples\pairs_example.csv` |
| 성능 평가 지표 산출 정확성 | 10 | 7쪽 FTE, REJ, FMR(t), FNMR(t) 수식<br>8쪽 EER(t1, t2 규칙), EER*<br>9쪽 ZeroFMR, ZeroFNMR, FMR100, FMR1000, 시간, 크기<br>12쪽: "EER: 페이지8의 EER (EER* 아님)", "등록 실패나 매칭 실패에 의한 matching 유사도가 없는 것은 모두 not-match로 처리" | `eval/core/src/MetricsCalculator.cpp:14-38` (곡선), `:40-52` (FMR100 등), `:54-76` (집계), `:78-111` (계산)<br>`eval/core/src/EerEstimator.cpp:22-46` (FVC 추정)<br>손 계산 테스트 `eval/tests/test_main.cpp:64-189` | **충족** (2절 줄 단위 대조) | ① FVC 추정의 **첫 번째 분기**([FNMR(t1), FMR(t1)]를 고르는 경우)를 직접 검증하는 손 계산 테스트가 없음. 기존 테스트는 정확 교차와 "otherwise" 분기만 다룸<br>② FMR1000 단독 테스트 없음 (FMR100과 같은 함수)<br>③ DET의 FMR10000 표시는 타인 시도가 1만 건 미만이면 사실상 ZeroFMR과 같은 값인데, 그런 주석이 없음 | **4 결과**: 표의 EER 비고 "[low, high], t_1, t_2" 설명 → "FMR / FNMR" 탭에서 교차점 확인 (실선 = FMR, 점선 = FNMR)<br>FMR1000 카드: 타인 비교가 1,000회 미만이면 주황색과 "(1,000회 미만)" 표시<br>DET: 타인 비교가 1만 회 미만이면 "FMR10000 = ZeroFMR" 표시와 "FMR step 1/N_I" 안내<br>슬라이드: 수식 ↔ 코드 줄 대조표, 손 계산 테스트(`testFvcFirstBranch`, `testFmr1000`)를 직접 풀어 보이기, `evaltests.exe` 실행 화면 (1330 통과) |
| 성능 리포트 생성 | 8 | 5쪽: "성능 리포트 문서 생성(MS-word형식, HTML형식, 리포트에 포함되는 그래프는 벡터 형식 그림(또는 pdf)로 별도 저장해야 함)"<br>10쪽 출력 그래프 예시 (DET, Score Distribution, FMR(t)/FNMR(t)) | 내용 `ReportBuilder.cpp:29-211`<br>생성과 그림 별도 저장 `eval/core/src/ReportGenerator.cpp:86-148`<br>HTML `eval/core/src/HtmlReportWriter.cpp:42`, Word `eval/core/src/DocxReportWriter.cpp:138`<br>그래프 4종 `eval/core/src/Chart.cpp:97` (DET), `:153` (분포), `:198` (ROC), `:232` (FMR/FNMR)<br>벡터 SVG·PDF·EMF `SvgCanvas.cpp`, `PdfCanvas.cpp`, `EmfCanvas.cpp` | **충족** (기능)<br>**부분** (가독성) | ① 표지와 요약이 없음. 핵심 결과(EER, 판정)가 1쪽 아래 표 안에 묻힘<br>② 한·영 혼용 ("reject scores with more than 3 decimals", "enroll=all; genuine=…", "80 images…", 오류 상세)<br>③ HTML 인쇄 시 1열이 너무 좁음 ("알고리즘 파일"이 3줄). 그림마다 한 쪽씩 쓰여 여백이 큼<br>④ 그래프: 인쇄하면 축 글씨가 작음 (Word에서 약 6pt). 분포 y축 눈금이 6.7/5.0/3.4/1.7%. 곡선을 색으로만 구분해 흑백 인쇄 시 FMR/FNMR 구분이 어려움. FMR=0 점이 1e-5 축에 세로선으로 붙음. DET의 "EER" 글자가 곡선과 겹침<br>⑤ 수식 부록이 평문 ("N_I,s>=t") | **5 리포트**: "리포트 항목" 선택 → "리포트 만들기" → "생성된 파일"의 report.html 열기 → 맨 위 요약 카드 6개 (EER · FMR100 · FMR1000 · FTE·FTA · 호출 오류 · K-NBTC 판정)와 한국어 개요, 아래첨자 수식 → 브라우저 인쇄 미리보기 (A4, 표 머리글 반복)<br>report.docx 열기 → `figures\` 폴더의 SVG · PDF · EMF 보여주기 (Word에서 확대해도 그림이 깨지지 않음) |
| 객체지향 설계 | 7 | 13쪽 항목명만 있음 ("객체지향 설계 7"). 11쪽: 평가 대상에 "소스 코드" 포함 | `eval/DESIGN.md` (182줄, 강의 주제 ↔ 코드 대응)<br>추상 클래스와 가상 함수 계층: `Canvas.h`, `Chart.h`, `EerEstimator.h`, `ReportWriter.h`, `ImageReader.h`, `SelectionRules.h`, `Errors.h` (모두 `eval/core/include/eval/`) | **충족** (설계)<br>**부분** (규칙 일관성) | ① "클래스 하나당 파일 하나"와 다르게 한 헤더에 여러 클래스: `SelectionRules.h` 15개, `Errors.h` 7개, `Chart.h` 5개, `ImageReader.h` 5개, `gui/Widgets.h` 4개<br>② GUI 스타일이 `main.cpp` 문자열과 화면별 하드코딩 색(`RunPage.cpp:274-287` 등)으로 흩어져 있음 | 슬라이드: `eval/DESIGN.md`의 상속도 (Chart → DetChart 등, 시험 규칙 12종, MessageTranslator 계층)와 "클래스 하나당 파일 하나" 규칙<br>"EER 계산" 콤보 = `EerEstimator` 가상 함수 교체 시연<br>`ImageReader` 다형성 (BMP/TIFF/PGM/RAW 같은 영상 판정)<br>`ReportBuilder`는 `const MessageTranslator&`만 알고 번역한다 (번역기를 바꿔 끼울 수 있음) |
| 설치 및 배포 완성도 | 3 | 13쪽 항목명. 14쪽 제출물: "실행 코드 (DLL, EXE) 및 기타 구동에 필요한 파일" | `installer/FpEval.iss` (구성요소: 프로그램 / 우리 DLL / 시험용 DLL 10종), `installer/build_installer.ps1`<br>결과물 `build-installer/FpEval-Setup-1.0.0.exe` (15.7 MB, 11-19 18:18. 이후 소스 변경 없음) | **충족** | ① 시연 PC(다른 PC)에서 설치 시험을 하지 않음<br>② 설치본의 우리 DLL은 32비트만 있음 (64비트 DLL 미포함)<br>③ 사용 설명서가 "사용 안내.txt" 한 장뿐 | 설치 파일 실행 → 구성요소 선택 (평가 프로그램 / 알고리즘 DLL 32·64비트 / 시험용 DLL) → 설치 → 시작 메뉴 "FpEval 지문인식 성능 평가" → 첫 실행에 기본 DLL이 골라진 화면 → `examples\pairs_example.csv`로 부분 평가 → "FpEval 제거" (설치 폴더가 남지 않음, 평가 결과는 `문서\FpEval`에 남음) |

---

## 2. 지표 수식 줄 단위 대조 (명세 7·8·9·12쪽)

| 지표 | 명세 | 코드 | 판정 |
|---|---|---|---|
| FTE | N_EF / N_Enroll (7쪽) | `MetricsCalculator.cpp:84`. 집계는 `:54-76`. READ_ERROR, FAIL, TIMEOUT, CRASH, MISMATCH 모두 등록 실패로 셈 | 일치. KISA 안내서 16쪽 정의("영상을 읽지 못하거나 특징량을 추출하지 못한 경우")와도 일치 |
| REJ_genuine / REJ_impostor | N_MF / N_match attempted (7쪽) | `:94-95`. 실제 수행한 매칭이 0이면 N/A | 일치 |
| FMR(t) | N_I,s≥t / N_I, N_I = 사전 정의된 전체 타인 시도 (7쪽) | `:14-38`. 분모는 실패를 포함한 계획 전체 타인 수 | 일치 |
| FNMR(t) | (N_G,EF + N_G,MF + N_G,s<t) / N_G (7쪽) | `:98` (실패 수 nGEF + nGMF를 곡선에 넘김), `:14-38` | 일치. 12쪽 "유사도가 없는 것은 모두 not-match" 충족 |
| EER | t1 = max{t \| FNMR ≤ FMR}, t2 = min{t \| FNMR ≥ FMR}, 합이 작은 쪽의 [low, high], (low+high)/2. 정확한 t가 있으면 그 값 (8쪽) | `EerEstimator.cpp:22-46`. 임계값 집합은 관측 점수(gms ∪ ims)이고, 그래프용으로 추가한 마지막 임계값은 제외 (`:25`). 정확 교차 `:27-28`, t1·t2 `:30-37`, 분기 `:42-43`, 평균 `:44` | 일치 |
| EER* | FMR*(t) = card{ims ≥ t} / (NIRA − REJ_NIRA), FNMR*(t) = card{gms < t} / (NGRA − REJ_NGRA) (8쪽) | `MetricsCalculator.cpp:98-101` (성공한 비교 수 nGOk, nIOk를 분모로, 실패 0) | 일치 |
| ZeroFMR / FMR100 / FMR1000 | FMR = 0, ≤1%, ≤0.1%에서 최저 FNMR (9쪽) | `:40-46`, `:103-106` | 일치 |
| ZeroFNMR | FNMR = 0에서 최저 FMR (9쪽) | `:47-52`, `:107`. 도달할 수 없으면 "정의되지 않음"으로 표시 | 일치 |

- 실측 확인 (우리 32비트 DLL, FVC2002)
  - FVC 프로토콜: EER 2.183% (GUI 실행)
  - 전체 조합: EER 1.582% (CLI)
  - 위 두 값은 이전 기준값과 같다.
- 참고: "FTA 처리 = N_MF로 집계"를 고르면 인식 템플릿 실패가 FNMR에는 N_G,MF로 들어간다. REJ 분모에는 들어가지 않는다. 이는 REJ 정의("실제로 수행한 matching attempt")에 맞다.

## 3. 평균 EER 4.24%와 산술평균 4.22%가 다른 이유

PROJECT.md 2.4절 표는 **서로 다른 두 빌드의 값을 섞었다.**

| 출처 | FVC2000 | FVC2002 | FVC2004 | 평균 |
|---|---|---|---|---|
| `experiments/results.csv:671-673` (v14-profile, **MinGW g++** fast-math, fpbench) | 4.700 | 1.582 | 6.391 | **4.225** |
| 제출 DLL (**MSVC** 32비트) + FpEvalCli 전체 조합, 오늘 재실행 (`audit\all\`) | 4.717 | 1.582 | 6.426 | **4.242** |

- 표의 DB별 값은 MinGW 실험값이다. 평균 4.24%는 MSVC 빌드(제출 DLL) 값이다.
- 차이의 원인은 컴파일러 부동소수 반올림이다. 지표 계산식 차이가 아니다.
  - fpbench MSVC 결과(4.242)와 평가 프로그램 결과(4.2417)가 같다. 그래서 두 EER 구현의 차이도 아니다.
- **수정안**: PROJECT.md 표를 4.72 / 1.58 / 6.43, 평균 4.24로 고친다.
  - 14쪽: "발표 및 시연과 불일치하는 제출물은 … 일괄 감점". 발표 자료에도 같은 값을 써야 한다.

## 4. GUI 5단계 실제 실행 점검 (캡처: `audit\cap_before\`)

| 단계 | 처음 쓰는 사람이 막히는 곳·문제 |
|---|---|
| 1 시험 설정 | DLL·DB를 고르지 않은 상태의 안내는 있다 ("DLL을 선택하세요.", `SetupPage.cpp:121`). 시작 버튼 차단 사유도 있다 (`AppState.cpp:159-169`).<br>문제: DB 요약이 영어다. iType 콤보 문구가 중복된다 ("2 - FVC2002_DB3 (300 × 300) FVC2002 DB3 (capacitive, 500 dpi)"). DLL 카드 가운데가 비어 있다. 경로 구분자가 섞여 있다. |
| 2 시험 규칙 | 등록 줄에 의미 없는 비활성 칸 2개가 있다. "seed"가 영어다. 계획 표는 좋다 (본인/타인 색 구분). |
| 3 실행 | "Enroll/Attempt 제한 시간", "Compare 제한 시간"이 영어다. 재수행 체크박스가 영어 상태명이다. 이벤트 로그가 대부분 영어다 ("worker 0 ready: 32-bit host, exports: undecorated (cdecl)").<br>**강제 종료 버튼이 비활성인데 빨간 글씨로 활성처럼 보인다.** 끝나도 상태 표시줄에 "완료"가 없다. |
| 4 결과 | 머리줄에 seed와 오류 요약이 없다. 지표 표 1열이 잘린다 ("평균 인식 템플릿 추출 시간"). 그래프 탭의 DET가 작게 그려져 글씨를 읽을 수 없다. 오류 목록 필터 항목이 영어다. |
| 5 리포트 | 지금 적용된 수식(EER 방법·FTA 처리)이 보이지 않는다. "평가 결과:" 경로가 줄바꿈으로 어색하게 끊긴다.<br>오류 대화상자는 코어 예외의 영어 메시지를 그대로 보여준다 (예: "불러오기 실패 / not a folder: …"). |
| 창 크기·HiDPI | `PassThrough` 배율 정책이라 125%·150%에서 글씨는 선명하다.<br>시작 크기 1280×820은 1920×1080 화면에서 150%(논리 1280×720)이면 세로가 넘친다. 1366×768 프로젝터도 마찬가지다. 이 PC는 1920×1080, 100%라서 문제가 없다. **시연 PC에서 확인이 필요하다.** |
| 성능 | DB를 고르면 모든 영상의 화소 해시를 GUI 스레드에서 계산한다 (`AppState.cpp:59-80`). FVC 80장은 문제없지만 큰 DB에서는 잠깐 멈춘다. |

## 5. 리포트·그래프 가독성 (FVC2004 전체 조합 리포트: `audit\report_before\`)

- Word 5쪽, HTML 인쇄 7쪽. 내용은 명세 항목을 모두 포함한다. 그래프 4종은 SVG·PDF·EMF로 별도 저장된다.
- 표지와 요약이 없다. 첫 쪽이 평가 개요 표(경로·해시)로 시작하고, EER은 1쪽 맨 아래 표에 있다.
- HTML 인쇄 시 개요 표 1열이 너무 좁다. 그림이 쪽마다 하나씩 들어가 아래 절반이 빈다.
- 그래프
  - 인쇄하면 축 글씨가 작다.
  - 분포 y축 눈금이 정수가 아니다 (6.7/5.0/3.4/1.7%).
  - 색으로만 곡선을 구분한다 (빨강/초록, 색각 이상·흑백 인쇄에 불리).
  - FMR = 0 구간이 1e-5 축에 세로선으로 그려진다.
  - ROC에 50% 위치의 진한 선이 하나 있다.
  - DET의 "EER" 글자가 곡선과 겹친다.
- 그래프 문구는 영어, 본문은 한국어다. 명세 10쪽 예시도 영어라서 그래프 영어는 유지해도 된다. 대신 본문의 영어 문구는 한국어로 바꾼다.
- K-NBTC 판정 표(EER ≤ 1%, FTE·FTA < 5%)는 안내서 15~16쪽과 맞는다. 다만 출처 표기가 없다.

## 6. 비정상 DLL 오류 감지 실측 (FVC2002, 워커 8, 제한 3 s / 2 s)

| DLL | 추출 결과 | 비교 결과 | 평가 완료 |
|---|---|---|---|
| dummy_crash | CRASH 13 | CRASH 1, SKIPPED 56 | 예 (워커 자동 재시작) |
| dummy_guard | CRASH 12 (보호 영역 쓰기) | SKIPPED 56 | 예 |
| dummy_exit | CRASH 22 (프로세스 종료) | SKIPPED 81 | 예 |
| dummy_hang | — | TIMEOUT 2 | 예 |
| dummy_overflow | MISMATCH 25 (템플릿 크기 초과) | SKIPPED 100 | 예 |
| dummy_badscore | — | MISMATCH 16 | 예 |
| dummy_precision | — | MISMATCH 23 (소수 넷째 자리) | 예 |
| dummy_fail | FAIL 15 | SKIPPED 53 | 예 |

- 실패한 등록 템플릿을 쓰는 비교는 SKIPPED로 남는다. SKIPPED는 FNMR에서 N_G,EF로, FMR 분모에서 N_I로 들어간다 (2절).

---

## 7. 발견 사항과 우선순위 (점수 영향 큼 → 작음)

| 순위 | 항목 | 관련 배점 | 근거 | 수정 규모 | 출력 영향 | 조치 |
|---|---|---|---|---|---|---|
| **P1-1** | GUI에서 seed 없는 비교쌍 목록을 불러오면 비교 순서를 섞지 않음 | 공정성 8, 부분평가 6 | `AppState.cpp:121`, `PlanFile.h:21` | 작음 (규칙 화면의 seed와 "무작위화" 체크를 적용) | 쌍 목록을 불러온 경우의 계획 순서만 바뀜 (의도한 차이) | **완료.** 시드 줄이 없는 비교쌍 목록은 항상 시험 규칙의 시드로 섞는다 (`PlanFile::load`, GUI·CLI 공통). 저장한 계획(시드 줄 있음)은 순서 그대로 재현 |
| **P1-2** | 강제 종료 버튼이 비활성인데 활성처럼 보임 | 오류감지 8 (시연) | `main.cpp:39` | QSS 1줄 | 없음 | **완료.** QSS의 `QPushButton#danger:disabled` 규칙으로 비활성 때 회색 (`gui/FpEval.qss`) |
| **P1-3** | 결과·실행 화면에 seed와 오류 요약(TIMEOUT a, CRASH b …)을 한눈에 표시 | 공정성 8, 오류감지 8 (시연) | `ResultsPage.cpp:25-34`, `RunPage.cpp:274-287` | 작음 | 없음 (화면만) | **완료.** 실행 준비 줄·결과 머리줄에 시드, 실행 카드와 결과 "호출 오류" 카드에 상태별 요약 (`StatusCounts`) |
| **P1-4** | PROJECT.md 2.4절 EER 수치 불일치 (MinGW 값과 MSVC 평균이 섞임) | 알고리즘 20 설명, 14쪽 불일치 감점 | 3절 | 문서 1곳 | 없음 | **완료.** PROJECT.md 표를 4.72 / 1.58 / 6.43, 평균 4.24 (MSVC 제출 DLL 값)로 통일 |
| **P2-1** | 화면 문구 한국어 통일: 제한 시간 라벨, seed, 상태명 표시(TIMEOUT→시간 초과 등), DB 요약, 점수 처리 문구 | GUI 8, 리포트 8 | 4절 | 중간 | 화면만 바꾸면 없음. 리포트 문구를 바꾸면 리포트만 의도한 차이 | **완료.** 라벨·상태명·DB 요약·점수 처리 문구 한국어. 코어 메시지는 표시 단계에서 `KoreanMessageTranslator`로 번역 |
| **P2-2** | 리포트 표지와 요약 카드 (EER·FMR100·FTE·판정·seed·DLL 해시 앞부분) | 리포트 8 | 5절 | 중간 | 리포트만 의도한 차이 | **완료.** 리포트 맨 위에 요약 카드 6개와 메타 줄 (별도 표지 쪽 대신 첫 쪽 상단). Word는 음영 칸 표로 같은 내용 |
| **P2-3** | 그래프 인쇄 가독성: 글씨 크기, 정수 눈금, 선 모양 구분(점선), FMR=0 세로선 정리, EER 라벨 위치, 공통 색 | 리포트 8 | 5절 | 중간 | 그래프만 의도한 차이. 지표는 그대로 | **완료.** 글자 15/13/12/11pt, 1·2·5 눈금, FNMR 점선·FMR 실선, 본인 파랑·타인 주황 (색각 검사 통과), FMR=0 점 제외와 ZeroFMR 표시, 라벨 겹침 회피, "-0.0" 눈금 제거 |
| **P2-4** | 리포트 화면에 적용 수식 표시와 선택 (결과 화면과 같은 설정 공유) | 완성도 12 | 1절 | 작음 | 없음 | **완료.** 리포트 화면 "적용 수식" 카드 (`MetricOptionsBox`, 결과 화면과 같은 설정 공유) |
| **P2-5** | FTE 행 비고에 원인별 횟수 (FAIL·TIMEOUT·CRASH·READ_ERROR·MISMATCH) | 완성도 12, 지표 10 | 7쪽 "횟수도 기입" | 작음 | 리포트 문구만 | **완료.** FTE·FTA 비고와 요약 카드에 원인별 횟수 |
| **P2-6** | FVC EER 첫 번째 분기와 FMR1000 손 계산 테스트 추가 | 지표 10 | 1절 | 작음 (테스트만) | 없음 | **완료.** `testFvcFirstBranch`, `testFmr1000` 손 계산 테스트 추가 (지표 코드는 고치지 않음) |
| **P3-1** | GUI 디자인 통일: QSS 한 곳, 하드코딩 색 제거, 단계 진행 표시(완료 ✓), 아이콘, 설정 화면 빈 공간, 결과 화면 그래프 크기, 표 1열 폭 | GUI 8, OOP 7 | 4절 | 큼 | 없음 | **완료.** `FpEval.qss` 한 곳 + `Theme`, 단계 표시(`StepList`), 아이콘(`Icons`), 지표 카드(`MetricTile`), 하드코딩 색 제거, 설정 카드 빈 공간과 표 열 폭 정리 |
| **P3-2** | HTML 인쇄 레이아웃 (1열 폭, 그림 쪽 나눔), 수식 부록 아래첨자 | 리포트 8 | 5절 | 작음 | 리포트만 | **완료.** A4 인쇄 CSS (열 폭, 그림 높이 제한, 표 머리글 반복, 쪽 나눔), 수식 아래첨자 (HTML `<sub>`, Word 아래첨자) |
| **P3-3** | 창 최소 크기와 작은 화면 대응 (시작 크기를 화면에 맞춤) | GUI 8 | `MainWindow.cpp:66` | 작음 | 없음 | **완료.** 시작 크기를 화면에 맞춤, 페이지를 스크롤 영역에 넣음 (최소 980×600) |
| **P3-4** | 이벤트 로그와 코어 오류 메시지 한국어화 | GUI 8 | `Evaluation.cpp`, 코어 `throw` 48곳 | 큼. `events.log`와 `extract/compare.csv`의 detail 글자가 바뀜 | **로그 바이트 비교가 깨짐.** 표시 단계에서만 번역하거나 로그는 그대로 두기를 권장 | **완료 (권장안).** 로그 파일은 영어 그대로 두고 화면·리포트에서만 번역 → 로그 바이트 비교 유지 |
| **P4-1** | 시연용 비교쌍 예시 파일과 설치본 64비트 DLL 동봉, 시연 PC 설치 시험 | 설치 3, 부분평가 6 | 1절 | 작음 (installer 갱신 필요) | 설치본 | **완료.** `examples\pairs_example.csv`와 64비트 DLL 동봉, 사용 안내 갱신. 무인 설치→실행→제거 시험에서 남는 파일 없음. 시험 중 찾은 호스트 고아 프로세스 문제 수정 (아래 8절) |
| **P4-2** | 한 헤더에 여러 클래스: 발표에서 "작은 계층은 한 헤더에 둠"으로 설명할지, 분리할지 | OOP 7 | 1절 | 분리하면 큼 | 없음 | **완료 (분리).** 동작이 있는 클래스는 하나당 파일 하나. 묶음 헤더 `Errors.h`·`Csv.h`·`Protocol.h`는 포함만 함 |
| **P4-3** | DB 해시 계산을 작업 스레드로 옮김 | GUI 8 | `AppState.cpp:59-80` | 중간 | 없음 | **완료.** `DatabaseLoader` (QThread)가 DB 읽기와 화소 해시를 작업 스레드에서 수행 |

---

## 8. 2단계 조치 결과 (검증)

- 빌드: 32·64비트 Release 모두 경고 0. `evaltests.exe` 두 빌드 모두 **1330 통과 / 0 실패** (1단계 1270 → 손 계산·표기·집계·그래프 검사 60개 추가).
- 출력 비교 (같은 입력 18가지: FVC 3개 DB, 전체 조합, 순번 범위, 계획 재현, 비교쌍 목록, 비정상 DLL 10종, 재수행, 리포트 다시 만들기)
  - 화면만 바꾼 단계: 시험 계획·로그·run.ini·지표·곡선 데이터·그래프가 조치 전과 바이트 단위로 같음.
  - 리포트 단계: 계획·로그·지표·그래프는 같고 리포트 파일만 의도한 차이.
  - 그래프 단계: 그래프 파일(16회 × 4종 × SVG·PDF·EMF)만 다르고 나머지는 같음.
  - 클래스 파일 분리 단계: 계획·로그·지표가 같고, 그래프 차이는 직전에 넣은 "-0.0" 눈금 수정(32곳)과 라벨 방향 수정(18곳)뿐.
- 지표: FVC2002 EER 2.183% (GUI), FVC2004 전체 조합 EER 6.426% (CLI) — 조치 전과 같음.
- 설치: 무인 설치 → 설치본 FpEvalCli로 32·64비트 DLL과 예시 비교쌍 목록 평가 → 무인 제거. 제거 후 설치 폴더가 남지 않음.
- 설치 시험 중 찾은 문제와 수정: 평가 프로그램이 호스트를 띄우는 순간 강제 종료되면, 일시 정지 상태로 만든 호스트가 Job에 들어가기
  전이라 `AlgoHost64.exe`가 영원히 남고 제거 후에도 그 파일이 남았다. 호스트를 처음부터 Job 안에서 만들도록 바꿨다
  (`AlgoWorker.cpp`, `PROC_THREAD_ATTRIBUTE_JOB_LIST`, 실패하면 예전 방식). 같은 조건 재현 시험: 수정 전 5회 중 고아 3개 → 수정 후 15회 중 0개.

### 남은 위험

- Word 화면 확인을 하지 못했다. 이 PC에서 Word 자동화(COM)가 조치 전 docx로도 멈춘다. docx의 XML이 모두 올바른 형식인지는 확인했다.
  시연 전에 report.docx를 Word로 한 번 열어 요약 카드와 아래첨자를 눈으로 확인해야 한다.
- K-NBTC 판정 기준 출처는 "KISA 안내서(2025년 11월) 15~16쪽"으로 적었다. 발표 자료에서도 같은 문서·쪽을 인용해야 한다.
- GUI는 64비트 전용이다 (32비트 DLL은 AlgoHost32로 실행하므로 평가에는 문제없음). 32비트 Windows에서는 설치되지 않는다.
- 시연 PC(다른 PC, 다른 배율·해상도)에서의 설치·화면 확인은 아직 하지 않았다.
