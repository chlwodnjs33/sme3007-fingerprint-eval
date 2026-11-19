# sme3007-fingerprint-eval

인하대학교 SME3007 (고급객체지향프로그래밍) 팀 프로젝트 — K-NBTC(KISA) 규격 지문 인식 알고리즘 DLL과
Windows용 지문 인식 성능 평가 프로그램.

## 구성

| 경로 | 내용 |
|---|---|
| `algo/` | 지문 알고리즘 코어 (Gabor 강화 → 세선화 → minutiae 추출 → MCC 매칭) 와 KISA DLL 래퍼. 클래스 구조는 [algo/DESIGN.md](algo/DESIGN.md) |
| `bench/` | 실험 도구: `fpbench` (EER/FMR 벤치마크), `fpviz` (단계별 시각화), `fpcheck` (회전·이동 견고성) |
| `tools/` | `exp.sh` (한 줄 실험), `dll_smoke.py` (DLL 호출 테스트) |
| `experiments/results.csv` | 모든 실험 결과 로그 |

## 빌드

제출용 32-bit DLL (Visual Studio 2022, 정적 CRT라 VC++ 재배포 패키지 불필요):

```sh
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32
cmake --build build-win32 --config Release
build-win32/Release/dllcheck.exe build-win32/Release/FpAlgo.dll   # KISA 인터페이스 호출 테스트
```

빠른 실험용 64-bit (MinGW + Ninja):

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## 데이터

수업 자료와 FVC DB는 저장소에 포함하지 않습니다 (재배포 불가).
`docs/프로젝트 관련 자료-*.zip`에서 아래 폴더로 압축을 풀어 사용합니다.

- `data/FVC2000_DB3_B` (iType 1, 448×478)
- `data/FVC2002_DB3_B` (iType 2, 300×300)
- `data/FVC2004_DB1_B` (iType 3, 640×480)

## 실험

```sh
build/fpbench                         # 3개 DB 전체 벤치마크
source tools/exp.sh; run mytag oriSigma=10   # 파라미터 바꿔 실험
```

개선이 잡음인지 확인 (손가락 단위 부트스트랩, P(better) 95% 이상이면 확실한 개선):

```sh
build/fpbench --no-round --dump-scores experiments/cmp/base
build/fpbench --no-round --dump-scores experiments/cmp/var --set gaborSigmaU=0.45
python tools/compare.py experiments/cmp/base experiments/cmp/var
```

## 평가 프로그램 (FpEval)

K-NBTC 규격 지문 DLL을 테스트 DB로 평가하고 리포트(HTML / Word)를 만드는 Windows 프로그램.

| 경로 | 내용 |
|---|---|
| `eval/core/` | 평가 엔진 `evalcore` (클래스마다 `.h` + `.cpp`): DB, 시험 규칙·계획, 알고리즘 워커, 평가 실행, 지표, 그래프(SVG/PDF/EMF), 리포트(HTML/Word) |
| `eval/host/` | `AlgoHost32.exe` / `AlgoHost64.exe`: DLL을 별도 프로세스에서 실행 (충돌·시간초과 격리, 보호 영역으로 버퍼 초과 탐지) |
| `eval/gui/` | Qt 6 GUI `FpEval.exe` |
| `eval/cli/` | 명령줄 실행기 `FpEvalCli.exe` |
| `eval/tests/` | 단위 테스트 `evaltests.exe`, 일부러 오작동하는 시험용 DLL (`dummy_*.dll`) |

클래스 구조와 수업 내용(클래스, 상속, 가상 함수, 연산자 오버로딩, 템플릿, 예외 처리 …)이 코드의 어디에 쓰였는지는
[eval/DESIGN.md](eval/DESIGN.md)에 정리했다.

### 빌드 (Visual Studio 2022 + Qt 6.8)

```sh
cmake -S . -B build-win32 -G "Visual Studio 17 2022" -A Win32      # AlgoHost32.exe, 32-bit DLL
cmake --build build-win32 --config Release
cmake -S . -B build-x64 -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build build-x64 --config Release                           # FpEval.exe (+ Qt 런타임, AlgoHost32/64 자동 복사)
build-x64/eval/Release/evaltests.exe                               # 단위 테스트
```

실행: `build-x64/eval/gui/Release/FpEval.exe`

### 설치 파일 (Inno Setup 6)

```powershell
winget install JRSoftware.InnoSetup                                   # 처음 한 번
powershell -ExecutionPolicy Bypass -File installer\build_installer.ps1  # 빌드 → 테스트 → build-installer\FpEval-Setup-1.0.0.exe
```

설치 파일에는 FpEval / FpEvalCli / AlgoHost32·64, Qt·VC++ 런타임, 우리 알고리즘 `algorithm\FpAlgo.dll`,
시험용 `testdll\dummy_*.dll`(선택), 사용 안내와 외부 라이브러리 고지가 들어간다.
관리자 권한 없이 "현재 사용자만" 설치도 된다. 모든 exe/dll에는 버전 정보가 들어간다 (`cmake/VersionInfo.cmake`).

명령줄: `FpEvalCli --dll FpAlgo.dll --db data/FVC2002_DB3_B --itype 2 --out results --preset fvc --workers 8`
