#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-env.log
: > "$LOG"

echo "=== doc claims vs live ===" >> "$LOG"
printf '%-22s %-46s %s\n' "CLAIM" "DOC" "LIVE" >> "$LOG"
check() {
  local name="$1" doc="$2" live="$3"
  if [ "$doc" = "$live" ]; then
    printf '%-22s %-46s MATCH\n' "$name" "$doc" >> "$LOG"
  else
    printf '%-22s %-46s DIFFERS: %s\n' "$name" "$doc" "$live" >> "$LOG"
  fi
}

check "uname -srm"    "Linux 6.18.33.2-microsoft-standard-WSL2 x86_64" "$(uname -srm)"
check "gcc"           "gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0"     "$(gcc --version | head -1)"
check "clang"         "Ubuntu clang version 18.1.3 (1ubuntu1)"          "$(clang --version | head -1)"
check "cmake"         "cmake version 3.28.3"                            "$(cmake --version | head -1)"
check "qemu-x86_64"   "qemu-x86_64 version 8.2.2 (Debian 1:8.2.2+ds-0ubuntu1.18)" "$(qemu-x86_64 --version | head -1)"
check "aarch64-gcc"   "aarch64-linux-gnu-gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0" "$(aarch64-linux-gnu-gcc --version | head -1)"

echo >> "$LOG"
echo "=== host CPU flags (doc: aes pclmulqdq avx2 avx512f vaes vpclmulqdq gfni sha_ni) ===" >> "$LOG"
grep -o -m1 'model name.*' /proc/cpuinfo >> "$LOG" 2>/dev/null || echo "  (no model name)" >> "$LOG"
for f in aes pclmulqdq avx2 avx512f vaes vpclmulqdq gfni sha_ni; do
  if grep -q -m1 -w "$f" /proc/cpuinfo; then echo "  $f: present" >> "$LOG"; else echo "  $f: ABSENT" >> "$LOG"; fi
done

echo >> "$LOG"
echo "=== MSVC 19.51.36257 on the Windows side ===" >> "$LOG"
if command -v cl.exe >/dev/null 2>&1; then
  cl.exe 2>&1 | head -2 >> "$LOG"
else
  echo "  cl.exe not on PATH from WSL (doc says located through vswhere)" >> "$LOG"
fi
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

