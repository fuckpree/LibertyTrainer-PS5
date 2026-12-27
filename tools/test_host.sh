#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
cxx="${CXX:-g++}"
"$cxx" -std=c++17 -Wall -Wextra -Werror -pthread "$root/versions/v0.1/test_trainer.cpp" -o "$work/v1"
"$work/v1"
"$cxx" -std=c++20 -Wall -Wextra -Werror -pthread "$root/versions/v0.2/test_trainer.cpp" -o "$work/v2"
"$work/v2"
for version in full teleport; do
  dir="$root/versions/$version"
  "$cxx" -std=c++20 -Wall -Wextra -Werror -pthread "$dir/test_menu.cpp" -o "$work/menu"
  "$work/menu"
  "$cxx" -std=c++20 -Wall -Wextra -Werror -pthread -I"$dir/test-fixtures" "$dir/test_native_bridge.cpp" -o "$work/native"
  "$work/native"
done
python3 "$root/tools/test_apply.py"
