#!/usr/bin/env bash
# 决定性取证：opencode 自身存储是否藏着被删源码原文 + 删除归属。
# 全部只读，timeout 保护，避免 9p/大库卡死。
set +e
C=/mnt/c/Users/liulilte
TO="$C/.local/share/opencode/tool-output"
DB="$C/.local/share/opencode/opencode.db"
GOAL="$C/.local/share/opencode/opencode-goal.log"
SNAP="$C/AppData/Local/Temp/opencode/snap_frozen/8a98e6f421f27b1acaf924390f8ba9e532d62ebc"
SDIFF="$C/.local/share/opencode/storage/session_diff"

echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"

echo
echo "===== A. snap_frozen hash dir 完整内容（22:03 第二次事故窗口）====="
timeout 20 find "$SNAP" -maxdepth 3 -printf '%y %10s %TY-%m-%d_%TH:%TM %p\n' 2>/dev/null | head -40

echo
echo "===== B. session_diff 完整内容（2:35）====="
timeout 20 find "$SDIFF" -maxdepth 3 -printf '%y %10s %TY-%m-%d_%TH:%TM %p\n' 2>/dev/null | head -40

echo
echo "===== C. tool-output 中含 AEAD 关键符号的文件（只读 grep，11-8~11-9 活跃期）====="
for sym in 'aead_arm_sve2_sha256' 'sve2_kernels' 'aead_ranges_overlap' 'aead_sha256_compress_bulk' 'SP241' 'sve2_kernels.c'; do
  n=$(timeout 60 grep -rlF "$sym" "$TO" 2>/dev/null | wc -l)
  echo "  sym '$sym' : $n files"
  timeout 60 grep -rlF "$sym" "$TO" 2>/dev/null | head -3 | sed 's/^/     /'
done
echo "  -- tool-output 时间范围 --"
timeout 20 find "$TO" -maxdepth 1 -type f -printf '%TY-%m-%d_%TH:%TM\n' 2>/dev/null | sort | sed -n '1p;$p'

echo
echo "===== D. opencode-goal.log 中 12:57 前后删除/清理动作（回答『是否我删的』）====="
echo "  -- 日志里所有 rm/delete/Remove/清理 关键行（前 30）--"
timeout 60 grep -rniE 'rm -rf|find .*-delete|Remove-Item|del /|清理|delete.*AEAD|AEAD.*delete' "$GOAL" "$GOAL.1" 2>/dev/null | head -30
echo "  -- 11-11 12:5x 附近记录（若日志带时间戳）--"
timeout 60 grep -nE '12:5[0-9]|12:57' "$GOAL.1" "$GOAL" 2>/dev/null | head -20

echo
echo "===== E. opencode.db 二进制中是否有 SVE2/SP241 原文（只读扫描，timeout 120）====="
for sym in 'aead_arm_sve2_sha256_blocks' 'sve2_kernels.c' 'aead_ranges_overlap'; do
  cnt=$(timeout 120 grep -a -c -F "$sym" "$DB" 2>/dev/null)
  echo "  db sym '$sym' : ${cnt:-0/timeout} matches"
done

echo
echo "===== F. opencode.db 结构（python sqlite3 只读 immutable，取表名与行数上限）====="
timeout 90 python3 - "$DB" <<'PY'
import sys, sqlite3
try:
    con = sqlite3.connect("file:%s?mode=ro&immutable=1" % sys.argv[1], uri=True, timeout=5)
    rows = con.execute("SELECT name, sql FROM sqlite_master WHERE type='table'").fetchall()
    print("  tables:", [r[0] for r in rows][:30])
    for name, sql in rows[:12]:
        try:
            c = con.execute("SELECT count(*) FROM '%s'" % name).fetchone()[0]
            print("  %-24s rows=%s" % (name, c))
        except Exception as e:
            print("  %-24s count err %s" % (name, str(e)[:60]))
    con.close()
except Exception as e:
    print("  sqlite open/query error:", str(e)[:200])
PY

echo
echo "===== G. Windows 系统还原点 #33 是否覆盖 F: 卷（vssadmin /For=F: 已查=无）====="
echo "  vssadmin /For=F: 返回『找不到该查询的项目』 => F: 无卷影保护，删除不可由卷影回滚"
echo DONE

