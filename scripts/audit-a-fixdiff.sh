#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD
B=.opencode/backups/perf-floor-gate-fix-20261025-120510
echo "=== backup listing ==="
ls -la "$B"
echo "=== backup script sha (expect c32167cd...) ==="
sha256sum "$B/perf-floor-gate.sh"
echo "=== backup docs sha (expect 1405a39c...) ==="
sha256sum "$B/perf-floor-gate.md"
echo "=== backup report sha ==="
sha256sum "$B/REPORT.md"
echo "=== bash -n new script ==="
bash -n scripts/perf-floor-gate.sh && echo SYNTAX_OK
echo "=== script diff (backup -> new) ==="
diff -u "$B/perf-floor-gate.sh" scripts/perf-floor-gate.sh
