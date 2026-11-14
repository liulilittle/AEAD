#!/usr/bin/env bash
# RECOVERY: opencode tool-output + snap_frozen git repo may hold the DELETED
# SVE2 kernel source AND the original 4 memory files. Read-only extraction.
set +e
C=/mnt/c/Users/liulilte
TO="$C/.local/share/opencode/tool-output"
GIT="$C/AppData/Local/Temp/opencode/snap_frozen/8a98e6f421f27b1acaf924390f8ba9e532d62ebc"
OUT=/mnt/f/AEAD/.opencode/tmp/recovered_candidates
mkdir -p "$OUT"

echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"

echo
echo "===== A. 3 个命中 SVE2 的 tool-output 文件：大小/时间/首行 ====="
HITS=$(timeout 60 grep -rlF 'aead_arm_sve2_sha256' "$TO" 2>/dev/null)
echo "$HITS" | while read f; do
  [ -z "$f" ] && continue
  echo "--- $f ---"
  echo "  size=$(wc -c < "$f") lines=$(wc -l < "$f") mtime=$(stat -c %y "$f" 2>/dev/null)"
  echo "  first 3 lines:"
  head -3 "$f" | cut -c1-200 | sed 's/^/    /'
  echo "  contains markers:"
  for s in 'aead_arm_sve2_sha256_blocks' 'sve2_kernels.c' 'aead_ranges_overlap' 'aead_sha256_compress_bulk' 'FIPS' 'SVE_SIG0' 'svxar'; do
    c=$(grep -acF "$s" "$f" 2>/dev/null); echo "    $s = $c"
  done
done

echo
echo "===== B. 这些 tool-output 是否含『完整源码』而非仅 grep 命中 ====="
echo "$HITS" | while read f; do
  [ -z "$f" ] && continue
  echo "--- $(basename "$f") ---"
  echo "  big lines (>200 chars): $(awk 'length>200{n++} END{print n+0}' "$f")"
  echo "  lines with 'void '/'static '/'int ' C decls: $(grep -acE '^(void|static|int|uint|size_t|#include|#define)' "$f")"
  echo "  bytes of aead_arm_sve2_sha256_blocks context:"
  grep -nF 'aead_arm_sve2_sha256_blocks' "$f" | head -5 | cut -c1-240 | sed 's/^/    /'
done

echo
echo "===== C. snap_frozen git 仓库结构 ====="
echo "  config:"; cat "$GIT/config" 2>/dev/null | sed 's/^/    /'
echo "  HEAD: $(cat "$GIT/HEAD" 2>/dev/null)"
echo "  objects dirs: $(find "$GIT/objects" -maxdepth 1 -type d 2>/dev/null | wc -l)"
echo "  loose objects count: $(find "$GIT/objects" -type f 2>/dev/null | wc -l)"
echo "  packed objects: $(find "$GIT/objects/pack" -type f 2>/dev/null | wc -l)"
echo "  lost-found/other count: $(find "$GIT/lost-found/other" -type f 2>/dev/null | wc -l)"
echo "  -- git log --all --oneline -20 --"
timeout 30 git -C "$GIT" log --all --oneline -20 2>&1 | head -20 | sed 's/^/    /'
echo "  -- git fsck --full (counts only) --"
timeout 60 git -C "$GIT" fsck --full 2>&1 | awk '{print $2}' | sort | uniq -c | sort -rn | head | sed 's/^/    /'
echo "  -- git cat-file --batch-all-objects: total objects + types --"
timeout 90 git -C "$GIT" cat-file --batch-all-objects --batch-check='%(objectname) %(objecttype) %(objectsize)' 2>/dev/null | awk '{t[$2]++; n++; if($2=="blob") b+=$3} END{print "    total="n; for(k in t) print "    type "k"="t[k]; print "    blob_total_bytes="b}' | sort | sed 's/^/    /'

echo
echo "===== D. git 仓库里是否有 AEAD/SVE2/记忆文件内容（按 blob 内容搜）====="
timeout 120 git -C "$GIT" cat-file --batch-all-objects --batch 2>/dev/null | \
  timeout 120 grep -a -l -E 'aead_arm_sve2_sha256|aead_ranges_overlap|sve2_kernels' 2>/dev/null | head
echo "  (上面若空，改用逐 blob 搜：)"
timeout 150 python3 - "$GIT" <<'PY'
import subprocess, sys
g = sys.argv[1]
p = subprocess.run(["git","-C",g,"cat-file","--batch-all-objects","--batch-check=%(objectname) %(objecttype)"], capture_output=True, text=True, timeout=120)
blobs = [l.split()[0] for l in p.stdout.splitlines() if l.endswith(" blob")]
print("  blobs:", len(blobs))
hits = {"sve2":[], "ranges":[], "memory":[], "sp241":[]}
for oid in blobs[:8000]:
    try:
        r = subprocess.run(["git","-C",g,"cat-file","blob",oid], capture_output=True, timeout=5)
        d = r.stdout
        if b"aead_arm_sve2_sha256" in d or b"sve2_kernels" in d: hits["sve2"].append((oid,len(d)))
        if b"aead_ranges_overlap" in d: hits["ranges"].append((oid,len(d)))
        if b"SP241" in d: hits["sp241"].append((oid,len(d)))
        if b"R1 zero-dependency" in d or b"跨项目复用记忆" in d: hits["memory"].append((oid,len(d)))
    except Exception: pass
for k,v in hits.items():
    print("  %-8s hits=%d %s" % (k, len(v), v[:5]))
PY

echo
echo "===== E. tool-output 全库：含『原四记忆文件』特征的（memory 2086 行等）====="
echo "  -- 跨项目复用记忆 / 冻结需求 --"
timeout 90 grep -rl -E '跨项目复用记忆|冻结需求|D-142|SP457|SP240' "$TO" 2>/dev/null | head -10 | sed 's/^/    /'
echo "  -- 任一 tool-output 大小 > 200KB（可能是整文件 read 输出）--"
timeout 30 find "$TO" -maxdepth 1 -type f -size +200k -printf '%10s  %f\n' 2>/dev/null | sort -rn | head -15 | sed 's/^/    /'

echo DONE

