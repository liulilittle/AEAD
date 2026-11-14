#!/usr/bin/env bash
# Read-only: do the /home/jay AEAD dirs contain a complete source tree we can
# restore F:\AEAD from?  NO restore, NO delete.
set +e

echo "===== candidate roots (WSL native ext4, fast) ====="
for r in /home/jay/native-ctrl /home/jay/sp6b /home/jay/aead-verify /home/jay/audit-a-build; do
  echo; echo "--- $r ---"
  ls "$r" 2>/dev/null | head -20
  echo "  CMakeLists.txt? $([ -e "$r/CMakeLists.txt" ] && echo yes || echo no)"
  echo "  src/?           $([ -d "$r/src" ] && echo yes || echo no)"
  echo "  include/?       $([ -d "$r/include" ] && echo yes || echo no)"
  echo "  tests/?        $([ -d "$r/tests" ] && echo yes || echo no)"
  echo "  .opencode/?    $([ -d "$r/.opencode" ] && ls "$r/.opencode" | tr '\n' ' ' || echo no)"
  echo "  sve2_kernels.c? $([ -e "$r/src/arm/sve2_kernels.c" ] && echo yes || echo no)"
done

echo; echo "===== which candidate has the newest src/arm/sve2_kernels.c (mtime) ====="
find /home/jay -maxdepth 5 -path '*/src/arm/sve2_kernels.c' 2>/dev/null -printf '%TY-%m-%d %TH:%TM  %p\n' | sort

echo; echo "===== any .opencode four-file set under /home/jay (memory/plan/process/discover) ====="
find /home/jay -maxdepth 4 -name 'memory.md' -path '*opencode*' 2>/dev/null | head

echo "== done =="

