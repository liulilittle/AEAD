#!/usr/bin/env bash
# Audit helper: list public API functions declared in include/aead/*.h but not
# defined in a built static library.
#
# Usage: scripts/check-missing.sh [LIB]
#        LIB defaults to build/wsl-release-native/libaead.a
#
# Exit codes: 0 = nothing missing, 1 = at least one declaration has no
# definition, 2 = the library or corpus is missing.
#
# The declaration scan joins continuation lines before matching.  A prototype
# wrapped over several lines is invisible to a line-oriented grep (measured:
# `AEAD_API ...\naead_name(` produced zero hits from the old pattern), and a
# silent under-report is worse than a loud one for an audit tool.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
ROOT="$(pwd)"
LIB="${1:-build/wsl-release-native/libaead.a}"
if [ ! -f "$LIB" ]; then
    echo "error: $LIB not built" >&2
    exit 2
fi

shopt -s nullglob
headers=(include/aead/*.h)
shopt -u nullglob
if [ "${#headers[@]}" -eq 0 ]; then
    echo "RESULT: FAIL -- no public header found under include/aead; the scan is not working"
    exit 1
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

nm -g --defined-only "$LIB" | awk 'NF>=3{print $NF}' | sort -u > "$TMP/defined.txt"
if [ ! -s "$TMP/defined.txt" ]; then
    echo "RESULT: FAIL -- no defined symbol found in $LIB; the scan is not working"
    exit 1
fi

python3 - "$TMP" "${headers[@]}" <<'PY' > "$TMP/declared.txt"
import io
import os
import re
import sys

tmp = sys.argv[1]
out = []
for path in sys.argv[2:]:
    raw = io.open(path, encoding='utf-8', errors='replace').read()
    joined = re.sub(r'\n\s*', ' ', raw.replace('\\\n', ' '))
    for m in re.finditer(r'AEAD_API\b[^;{]*?\b(aead_[A-Za-z0-9_]*)\s*\(',
                         joined):
        out.append(m.group(1))
for name in sorted(set(out)):
    sys.stdout.write(name + '\n')
PY

if [ ! -s "$TMP/declared.txt" ]; then
    echo "RESULT: FAIL -- no AEAD_API declaration parsed; the scan is not working"
    exit 1
fi

comm -23 "$TMP/declared.txt" "$TMP/defined.txt" > "$TMP/missing.txt"
declared=$(wc -l < "$TMP/declared.txt")
missing=$(wc -l < "$TMP/missing.txt")

echo "declared=$declared missing=$missing"
if [ "$missing" -ne 0 ]; then
    echo "=== declarations with no definition ==="
    cat "$TMP/missing.txt"
    echo "RESULT: FAIL -- $missing of $declared declaration(s) have no definition in $LIB"
    exit 1
fi
echo "RESULT: PASS -- all $declared declaration(s) are defined in $LIB"
