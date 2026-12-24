#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p build
for t in test_*.cpp; do
  g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -o "build/${t%.cpp}" "$t"
  "build/${t%.cpp}"
done
python3 test_webflasher.py
