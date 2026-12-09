#!/bin/bash
# 발표 근거 측정: 64비트 FpAlgo.dll (제출본), 현재 빌드의 FpEvalCli
set -u
OUT=$(cygpath -m "$1"); mkdir -p "$1"
CLI=/c/Project/build-x64/eval/Release/FpEvalCli.exe
DLL=C:/Project/build-x64/Release/FpAlgo.dll
D=C:/Project/data
TD=C:/Project/build-x64/eval/Release
run() { name=$1; shift; echo "== $name"; start=$(date +%s.%N); "$CLI" "$@" > "$1_$name.stdout" 2>&1; rc=$?; end=$(date +%s.%N); echo "exit $rc wall $(echo "$end - $start" | bc)s"; grep -E "^EER|elapsed|완료|Finished" "$1_$name.stdout" | head -3; }
cd "$1"
# 1) DB별 모든 순서쌍 (명세 방식) + 리포트(그래프 포함)
for spec in "FVC2000_DB3_B 1" "FVC2002_DB3_B 2" "FVC2004_DB1_B 3"; do
  set -- $spec
  name=all_$1
  echo "== $name"; s=$(date +%s); "$CLI" --dll $DLL --db $D/$1 --itype $2 --preset all --workers 16 --report html,docx --out "$OUT/$name" > "$name.stdout" 2>&1; echo "exit $? $(( $(date +%s) - s ))s"; grep -E "^EER" "$name.stdout"
done
# 2) 병렬 수에 따른 시간 (FVC2002 모든 순서쌍, 템플릿 저장 안 함)
for w in 1 4 16; do
  name=workers_$w
  echo "== $name"; s=$(date +%s.%N); "$CLI" --dll $DLL --db $D/FVC2002_DB3_B --itype 2 --preset all --workers $w --no-templates --report none --out "$OUT/$name" > "$name.stdout" 2>&1; e=$(date +%s.%N); echo "exit $? wall $(python -I -c "print(round($e-$s,1))")s"; grep -E "^EER" "$name.stdout"
done
# 3) 오류 DLL 10종 (FVC2002, 병렬 8, 제한 3 s / 2 s)
for d in ok crash guard exit hang overflow overread badscore precision fail; do
  name=dummy_$d
  echo "== $name"; "$CLI" --dll $TD/dummy_$d.dll --db $D/FVC2002_DB3_B --itype 2 --workers 8 --timeout-extract 3000 --timeout-compare 2000 --no-templates --report none --out "$OUT/$name" > "$name.stdout" 2>&1; echo "exit $?"
done
echo DONE
