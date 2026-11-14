#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-scope.log"
: > "$LOG"

# For each scoped gate, compute which registered tests its ctest calls do NOT
# run -- read from CTestTestfile.cmake (NOT ctest -N, which clobbers).
for pair in "sp5-tls:tls" "tls-legacy-fix:tls|kdf|sp5|cxx|api_core"; do
  d="build/${pair%%:*}"
  pat="${pair#*:}"
  echo "=== $d (pattern: $pat) ===" >> "$LOG"
  # registered names
  grep -rhoE 'add_test\(\s*[A-Za-z0-9_-]+' "$d/tests" 2>/dev/null \
    | sed 's/.*add_test(\s*//' | sort -u > "$ROOT/.opencode/tmp/sc-reg"
  # names matching the -R pattern (ctest -R matches the name as a regex)
  grep -E "$pat" "$ROOT/.opencode/tmp/sc-reg" | sort -u > "$ROOT/.opencode/tmp/sc-ran"
  echo "  registered=$(wc -l < "$ROOT/.opencode/tmp/sc-reg") would-run=$(wc -l < "$ROOT/.opencode/tmp/sc-ran")" >> "$LOG"
  echo "  excluded (first 8):" >> "$LOG"
  comm -23 "$ROOT/.opencode/tmp/sc-reg" "$ROOT/.opencode/tmp/sc-ran" | head -8 | sed 's/^/    /' >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

