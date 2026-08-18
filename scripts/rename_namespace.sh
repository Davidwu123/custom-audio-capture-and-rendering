#!/usr/bin/env bash
# One-time migration helper: rename internal agoralib3a/lib3a identifiers to cadl.
# Safe to re-run (idempotent). Intended for the initial extraction from the
# internal source repository; kept in-repo as documentation of the rename.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

COUNT=$(find include src tests samples docs -type f \
    \( -name '*.h' -o -name '*.cpp' -o -name '*.mm' -o -name '*.m' -o -name '*.md' \) \
    2>/dev/null | wc -l | tr -d ' ')

if [ "$COUNT" -eq 0 ]; then
    echo "no source files found; nothing to rename"
    exit 0
fi

# Order matters: replace the most specific identifiers first.
find include src tests samples docs -type f \
    \( -name '*.h' -o -name '*.cpp' -o -name '*.mm' -o -name '*.m' -o -name '*.md' \) \
    -exec perl -pi -e '
        s/agoralib3a/cadl/g;
        s/AGORA_LIB3A_TESTING/CADL_TESTING/g;
        s/LIB3A_LOG/CADL_LOG/g;
        s/Lib3A/Cadl/g;
        s/lib3a/cadl/g;
        s/LIB3A/CADL/g;
        s/0x3A3A/0xCA01/g;
    ' {} +

echo "renamed identifiers in $COUNT files"

if grep -ril 'agoralib3a\|lib3a' include src tests samples 2>/dev/null; then
    echo "ERROR: leftover internal identifiers found (see above)" >&2
    exit 1
fi
echo "clean: no agoralib3a/lib3a identifiers remain"
