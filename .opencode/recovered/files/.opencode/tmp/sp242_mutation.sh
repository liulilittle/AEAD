#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp242-mutation.log
: > "$LOG"

# The new rule 1.9 says a table must name its backend.  Verify the doc now does,
# and that the claim is falsifiable: the "ours" numbers must actually change when
# the backend changes (otherwise naming it would be decorative).
echo "=== rule 1.9 present ===" >> "$LOG"
grep -c 'Name the backend you measured' docs/performance.md | sed 's/^/  hits: /' >> "$LOG"

echo >> "$LOG"
echo "=== does the doc's §5 backend list match the measured selection? ===" >> "$LOG"
grep -oE 'MD5 → `[a-z0-9-]+`|SHA-1/SHA-224/SHA-256 → `[a-z0-9-]+`|SHA-384/SHA-512[^→]*→ `[a-z0-9-]+`|SHA3-\*/SHAKE\* → `[a-z0-9-]+`|BLAKE2b/BLAKE2s → `[a-z0-9-]+`' docs/performance.md >> "$LOG"

echo >> "$LOG"
echo "=== falsifiability: our numbers must move with the backend ===" >> "$LOG"
BIN=./build/wsl-release-native/tests/digest/bench_digest
a=$(timeout 200 "$BIN" 2>/dev/null | awk '/^SHA-256/{print $2}')
b=$(AEAD_DIGEST_BACKEND=soft timeout 200 "$BIN" 2>/dev/null | awk '/^SHA-256/{print $2}')
echo "  SHA-256 auto=$a soft=$b" >> "$LOG"
if [ "$a" != "$b" ]; then echo "  DIFFER -> naming the backend is load-bearing" >> "$LOG"; else echo "  IDENTICAL -> naming would be decorative" >> "$LOG"; fi

echo >> "$LOG"
echo "=== §9 new table present and old table marked superseded ===" >> "$LOG"
grep -c 'Ours (auto, gfni)' docs/performance.md | sed 's/^/  auto-table hits: /' >> "$LOG"
grep -c 'Superseded 2026-10-22' docs/performance.md | sed 's/^/  superseded hits: /' >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

