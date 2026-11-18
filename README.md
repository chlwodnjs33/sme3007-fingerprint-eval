# sme3007-fingerprint-eval

인하대학교 SME3007 (고급객체지향프로그래밍) 팀 프로젝트 — K-NBTC(KISA) 규격 지문 인식 알고리즘 DLL과
Windows용 지문 인식 성능 평가 프로그램.

## 구성

| 경로 | 내용 |
|---|---|
| `algo/` | 지문 알고리즘 코어 (Gabor 강화 → 세선화 → minutiae 추출 → MCC 매칭) 와 KISA DLL 래퍼 |
| `bench/` | 실험 도구: `fpbench` (EER/FMR 벤치마크), `fpviz` (단계별 시각화), `fpcheck` (회전·이동 견고성) |
| `tools/` | `exp.sh` (한 줄 실험), `dll_smoke.py` (DLL 호출 테스트) |
| `experiments/results.csv` | 모든 실험 결과 로그 |

## 빌드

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
