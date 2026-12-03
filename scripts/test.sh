#!/usr/bin/env bash
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
mkdir -p "$ROOT/build/tests"
for test in "$ROOT"/Horno/tests/test_*.cpp; do
    name=$(basename "$test" .cpp)
    sources=("$test")
    if [[ "$name" == test_display || "$name" == test_program_display || "$name" == test_reading_display ]]; then sources+=("$ROOT/Horno/Display.cpp"); fi
    g++ -std=c++17 -Wall -Wextra -Werror -pthread -I"$ROOT/Horno/tests/stubs" "${sources[@]}" -o "$ROOT/build/tests/$name"
    "$ROOT/build/tests/$name"
done
