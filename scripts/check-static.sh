#!/usr/bin/env bash
# cppcheck over this repo's own C/C++ (engine, tests, Cascades app).
set -euo pipefail
cd "$(dirname "$0")/.."
cppcheck --enable=warning,performance,portability --library=qt --inline-suppr \
  --error-exitcode=1 --std=c++17 -D__GNUC__ \
  --suppress=missingIncludeSystem --suppress=missingInclude \
  -I engine/include \
  engine/src engine/port engine/include test app/src
