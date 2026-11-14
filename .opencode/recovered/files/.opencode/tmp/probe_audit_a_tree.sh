#!/usr/bin/env bash
# Phase 1/2 聚焦：用户质疑「穷尽」成立——发现了从未搜过的 audit-a-* AEAD 树。
# 查 /home/jay 下所有 AEAD/audit 相关树：是否含 SVE2 内核、时间、完整度。
# 有界 + timeout 保护。Read-only.
set +e
echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"

echo
echo "===== A. /home/jay 顶层全部目录（找漏搜的 AEAD 树）====="
timeout 30 ls -la /home/jay 2>/dev/null | grep '^d' | awk '{print $6,$7,$8,$9}' | sort -k4 | head -120

echo
echo "===== B. 所有含 src/ + CMakeLists.txt 的 /home/jay 顶层树（AEAD 候选）====="
timeout 60 find /home/jay -maxdepth 1 -mindepth 1 -type d 2>/dev/null | while read d; do
  if [ -d "$d/src" ] && [ -f "$d/CMakeLists.txt" ]; then
    nf=$(timeout 15 find "$d" -type f 2>/dev/null | wc -l)
    sve="no"
    [ -e "$d/src/arm/sve2_kernels.c" ] && sve="YES"
    has256="no"
    timeout 15 grep -rlq 'aead_arm_sve2_sha256_blocks' "$d/src" "$d/tests" 2>/dev/null && has256="YES"
    mem="-"
    [ -e "$d/.opencode/memory.md" ] && mem=$(wc -l < "$d/.opencode/memory.md")
    newest=$(timeout 15 find "$d/src" -type f -printf '%T@\n' 2>/dev/null | sort -rn | head -1)
    newest=$(date -d "@${newest%.*}" '+%m-%d_%H:%M' 2>/dev/null)
    echo "  $(basename "$d"): files=$nf sve2_kernel=$sve sha256sym=$has256 mem=$mem newest_src=$newest"
  fi
done

echo
echo "===== C. 重点：audit-a-iso / audit-a-build 详情 ====="
for d in /home/jay/audit-a-iso /home/jay/audit-a-build /home/jay/audit-a; do
  echo "--- $d ---"
  [ -d "$d" ] || { echo "  (absent)"; continue; }
  echo "  mtime=$(stat -c %y "$d" 2>/dev/null)"
  echo "  files=$(timeout 20 find "$d" -type f 2>/dev/null | wc -l)"
  for p in src/arm/sve2_kernels.c src/arm/aead_arm_internal.h src/core/aead_core.c tests/arm/CMakeLists.txt .opencode/memory.md; do
    [ -e "$d/$p" ] && echo "    HAVE $p" || echo "    miss $p"
  done
  echo "  sve2 sha256 sym: $(timeout 15 grep -rl 'aead_arm_sve2_sha256_blocks' "$d" 2>/dev/null | head -3)"
  echo "  sp240 ranges_overlap marker: $(timeout 15 grep -rl 'a==b' "$d/src/core/aead_core.c" 2>/dev/null | head -1)"
done

echo
echo "===== D. o-fn1 日志时间（这批审计日志是否 11-11 之后）====="
timeout 20 find /home/jay/o-fn1 -maxdepth 1 -type f -printf '%TY-%m-%d_%TH:%TM  %f\n' 2>/dev/null | sort | head -30
echo "  o-fn1 dir mtime=$(stat -c %y /home/jay/o-fn1 2>/dev/null)"

echo
echo "===== E. 全 /home/jay 搜 sve2_kernels.c（文件名级，timeout 保护）====="
timeout 60 find /home/jay -name 'sve2_kernels.c' 2>/dev/null | head -20
echo "(空 = 仍无 SVE2 内核副本)"

echo
echo "===== F. 4 个 F: candidate 项目是否内嵌 AEAD 源（深层）====="
for base in /mnt/f/clua /mnt/f/crpc /mnt/f/rtsc /mnt/f/vgww; do
  [ -d "$base" ] || continue
  hit=$(timeout 30 find "$base" -type f \( -name 'aead_core.c' -o -name 'sve2_kernels.c' -o -name 'gcm.c' -o -name 'chacha20.c' \) 2>/dev/null | head -5)
  echo "  $(basename "$base"): ${hit:-<no aead source files>}"
done

echo
echo "===== G. Windows 系统还原点（PowerShell，用户说『恢复三』）====="
echo DONE

