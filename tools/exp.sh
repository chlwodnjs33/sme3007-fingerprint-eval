#!/usr/bin/env bash
# Experiment helper. Source it, then:  run <tag> name=value name=value ...
# Prints one summary line; full rows are appended to experiments/results.csv.
FPBENCH="${FPBENCH:-./build/fpbench.exe}"
run() {
  local tag=$1; shift
  local args=()
  for s in "$@"; do args+=(--set "$s"); done
  printf "%-40s" "$tag"
  "$FPBENCH" --tag "$tag" "${args[@]}" | awk '
    /^FVC/  { e = e sprintf("%6.2f ", $2); f = f sprintf("%6.2f ", $3) }
    /^MEAN/ { printf "EER %6.2f  FMR100 %6.2f | EER/DB %s| FMR100/DB %s\n", $2, $3, e, f }'
}
