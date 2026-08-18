#!/usr/bin/env bash
# Check that all C/C++/ObjC sources are clang-format clean.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

if ! command -v clang-format >/dev/null 2>&1; then
    echo "clang-format not found" >&2
    exit 1
fi

FAILED=0
while IFS= read -r -d '' file; do
    if ! clang-format --dry-run -Werror "$file" >/dev/null 2>&1; then
        echo "not formatted: $file"
        FAILED=1
    fi
done < <(find include src tests samples -type d \( -name build -o -name .cxx \) -prune -o -type f \
    \( -name '*.h' -o -name '*.cpp' -o -name '*.mm' \) -print0)

if [ "$FAILED" -ne 0 ]; then
    echo "run 'clang-format -i <file>' on the files above" >&2
    exit 1
fi
echo "format check passed"
