#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build=${1:-build-host}
cmake --build "$build" --target t2500 t25_check
ctest --test-dir "$build" --output-on-failure
testdir=$(mktemp -d "$build/check.XXXXXXXX")
trap 'rm -rf -- "$testdir"' EXIT
export T25_TEST_DATA="$testdir"
check="$build/t25_check"
"$check" save
"$check" aim 0
"$check" aim 2
for wave in 0 2 6 14; do
    T25_DEPART=1 "$check" transition "$wave"
done
"$check" effects
for params in "34 2" "35 6" "32 0 pause" "30 0 bonus" "30 16 bonus" "30 32 bonus"; do
    read -ra args <<<"$params"
    "$check" "${args[@]}"
done
# Compare scene transitions, cycle count, sample count and PCM hash.
events(){ sed -E 's/ beams .*$//;s/^max counts .* samples /samples /' "$1"; }
for depart in 0 1; do
    T25_DEPART=$depart "$check" 43 >"$testdir/stereo"
    T25_DEPART=$depart T25_FLAT=1 "$check" 43 >"$testdir/flat"
    diff -u <(events "$testdir/flat") <(events "$testdir/stereo")
    tail -1 "$testdir/stereo"
done
