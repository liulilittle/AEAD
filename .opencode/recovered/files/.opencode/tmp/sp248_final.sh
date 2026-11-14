#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp248-final.log"
: > "$LOG"

echo "=== gate on real tree ===" >> "$LOG"
python3 scripts/check-doc-pair-consistency.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp248_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== the two fixes ===" >> "$LOG"
grep -n 'aeada_chacha20_ctx' docs/api/aead_chacha20.zh.md >> "$LOG" 2>&1 || echo "  zh typo GONE" >> "$LOG"
grep -c 'AEAD_TLS_HS_MILESTONE' docs/api/aead_tls_handshake.en.md >> "$LOG" 2>&1
grep -c 'AEAD_TLS_HS_MILESTONE' include/aead/aead_tls_handshake.h >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== no other aeada_ typos anywhere ===" >> "$LOG"
grep -rn 'aeada_' docs/ include/ src/ tests/ 2>/dev/null | grep -v '.opencode' | head -5 >> "$LOG" || echo "  none" >> "$LOG"

cat "$LOG"

