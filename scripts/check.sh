#!/usr/bin/env bash
# Runs the checks required before a change is done (Linux).
# Usage: scripts/check.sh
set -euo pipefail
cd "$(dirname "$0")/.."

mapfile -t sources < <(git ls-files --cached --others --exclude-standard '*.h' '*.cpp')
mapfile -t implementations < <(git ls-files --cached --others --exclude-standard '*.cpp')
jobs=$(nproc)

echo "== Formatting"
clang-format --dry-run --Werror "${sources[@]}"

echo "== Build and tests"
[[ -d build/debug ]] || cmake --preset debug
cmake --build --preset debug
ctest --preset debug --parallel "$jobs"

echo "== Memory checks (engine and model)"
[[ -d build/sanitize ]] || cmake --preset sanitize
cmake --build --preset sanitize --target valtor_unit_tests
./build/sanitize/tests/valtor_unit_tests

echo "== Static analysis"
printf '%s\0' "${implementations[@]}" |
    xargs -0 -P "$jobs" -n 2 clang-tidy -p build/debug --quiet

echo "All checks passed."
