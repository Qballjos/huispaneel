#!/usr/bin/env bash
# Elke test staat op zichzelf, dus ze bouwen en draaien tegelijk, hooguit een per processorkern.
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p build
een() {
  g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -o "build/${1%.cpp}" "$1"
  "build/${1%.cpp}"
}
export -f een
printf '%s\n' test_*.cpp | xargs -P "$(nproc)" -I{} bash -euc 'een {}'
python3 test_webflasher.py
