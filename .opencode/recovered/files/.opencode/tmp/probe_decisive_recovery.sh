#!/usr/bin/env bash
# DECISIVE: are the deleted AEAD sources recoverable from opencode tool-output?
# Strictly bounded (head / grep -m / timeout). No full-file scans of GB blobs.
set +e
C=/mnt/c/Users/liulilte
TO="$C/.local/share/opencode/tool-output"
GIT="$C/AppData/Local/Temp/opencode/snap_frozen/8a98e6f421f27b1acaf924390f8ba9e532d62ebc"

echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"

echo
echo "===== A. 命中『跨项目复用记忆/冻结需求/SP457/SP240』的 tool-output ====="
MEMF=$(timeout 60 grep -rl -E '跨项目复用记忆|冻结需求|SP457' "$TO" 2>/dev/null | head -5)
for f in $MEMF; do
  echo "--- $(basename "$f") size=$(wc -c < "$f") lines=$(wc -l < "$f") ---"
  head -5 "$f" | cut -c1-180 | sed 's/^/    /'
  echo "  markers: memory=$(grep -ac '跨项目复用记忆' "$f") 冻结需求=$(grep -ac '冻结需求' "$f") SP457=$(grep -ac 'SP457' "$f") SP240=$(grep -ac 'SP240' "$f')"
done

echo
echo "===== B. 巨型 tool-output 的头部格式（只读前 8 行，判定是否源码 dump）====="
for f in $(timeout 30 find "$TO" -maxdepth 1 -type f -size +100M -printf '%p\n' 2>/dev/null | head -8); do
  echo "--- $(basename "$f") size=$(stat -c %s "$f") ---"
  head -c 600 "$f" 2>/dev/null | head -8 | cut -c1-160 | sed 's/^/    /'
done

echo
echo "===== C. sve2_kernels.c 行号是否连续（全量 dump vs 仅命中行）====="
F1="$TO/tool_1c64e9a8e001PBnB1CYEQiGX5Z"
echo "  在 tool_1c64e9a8e 中取样 sve2_kernels.c.sp222-final 的行号序列："
timeout 30 grep -a -m 25 'sve2_kernels.c.sp222-final:' "$F1" 2>/dev/null | sed -E 's/.*sve2_kernels\.c\.sp222-final:([0-9]+):.*/\1/' | tr '\n' ' ' | cut -c1-200
echo
echo "  （若行号 1,2,3,...连续 = 全量源码;若 23,402,404 跳跃 = 仅命中行,不可据此恢复全文）"

echo
echo "===== D. 这些 grep 输出是否含『函数体』（SVXAR/SVE_SIG0/uint32_t w[64] 等内核实现行）====="
for sym in 'svxar' 'svld1' 'SVE_SIG0' 'SVE_ROTR' 'w\[64\]' 'uint32_t w' 'for (i = 16' 'svwhilelt'; do
  c=$(timeout 30 grep -acE "$sym" "$F1" 2>/dev/null)
  echo "    '$sym' = ${c:-0}"
done
echo "  （若全 0 = 只有声明命中,无函数体,不能恢复内核实现）"

echo
echo "===== E. snap_frozen git 仓库（用 GIT_DIR 正确打开）====="
export GIT_DIR="$GIT"
echo "  -- refs --"
timeout 20 git show-ref 2>&1 | head -10 | sed 's/^/    /'
echo "  -- log --oneline -5 --"
timeout 20 git log --oneline -5 2>&1 | head -6 | sed 's/^/    /'
echo "  -- ls-tree HEAD 顶层 --"
timeout 20 git ls-tree HEAD 2>&1 | head -20 | sed 's/^/    /'
echo "  -- 全 blob 中是否有 AEAD 特征（限量 3000 blob）--"
timeout 120 python3 - "$GIT" <<'PY'
import subprocess, sys
g = sys.argv[1]
env = dict(GIT_DIR=g)
try:
    p = subprocess.run(["git","cat-file","--batch-all-objects","--batch-check=%(objectname) %(objecttype)"], capture_output=True, text=True, timeout=60, env={**__import__('os').environ, **env})
    blobs = [l.split()[0] for l in p.stdout.splitlines() if l.endswith(" blob")]
    print("    total blobs:", len(blobs))
    hit = {}
    for oid in blobs[:3000]:
        try:
            r = subprocess.run(["git","cat-file","blob",oid], capture_output=True, timeout=5, env={**__import__('os').environ, **env})
            d = r.stdout
            if b"aead_arm_sve2_sha256" in d or b"sve2_kernels" in d: hit["sve2"]=hit.get("sve2",0)+1
            if b"aead_ranges_overlap" in d: hit["ranges"]=hit.get("ranges",0)+1
            if "跨项目复用记忆".encode() in d or b"R1 zero-dependency" in d: hit["memory"]=hit.get("memory",0)+1
        except Exception: pass
    print("    hits:", hit)
except Exception as e:
    print("    git query error:", str(e)[:150])
PY
unset GIT_DIR

echo
echo "===== F. 结论判据 ====="
echo "  若 D 全 0 且 C 行号跳跃 => grep 输出只含命中行,无法恢复完整源码"
echo "  若 A 的记忆文件是完整 read 输出 => 原四文件可部分恢复"
echo "  若 E 的 git 是 AEAD 树 => 可 checkout 完整历史"
echo DONE

