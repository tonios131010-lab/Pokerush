#!/usr/bin/env bash
# Lancer après python3 tools/build.py depuis la racine des sources.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests
cc=(gcc -std=c11 -O1 -Isim -Isrc -Ibuild/gen)
objects=()
for source in src/game/{battle,ai,trainer}.c build/gen/{data,assets}.c; do
  obj="build/tests/$(basename "$source" .c).o"
  "${cc[@]}" -c "$source" -o "$obj"
  objects+=("$obj")
done
for test in test_data test_mechanics test_battle rc_shop test_selection test_paths test_trainer lab; do
  "${cc[@]}" "tests/$test.c" "${objects[@]}" -o "build/tests/$test"
  if [[ "$test" != lab ]]; then "build/tests/$test"; fi
done
