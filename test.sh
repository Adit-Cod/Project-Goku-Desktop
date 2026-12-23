#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p dist
for name in runner model; do
    "${CXX:-g++}" -O2 -Wall -Wextra -std=c++17 "tests/$name.cpp" -o "dist/test-$name"
    "dist/test-$name"
done
