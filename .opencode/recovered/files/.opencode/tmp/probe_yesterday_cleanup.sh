#!/usr/bin/env bash
# 定向取证（用户新线索）：「昨天清理时删除了」「恢复三」。
# 不重跑旧穷尽搜索；只查清理动作痕迹与命名还原点。Read-only.
set +e
echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"

echo
echo "===== A. 名为『恢复三』及变体的还原点（有界） ====="
for base in /mnt/f /home/jay; do
  echo "-- $base --"
  find "$base" -maxdepth 4 \( -iname '*恢复三*' -o -iname '*restore3*' -o -iname '*recover3*' -o -iname '*huifu3*' -o -iname '*backup3*' -o -iname '*restore*' -o -iname '*recover*' \) 2>/dev/null | grep -viE 'node_modules|\.cache' | head -30
done
echo "-- C: 用户目录（maxdepth 3）--"
find /mnt/c/Users -maxdepth 3 \( -iname '*恢复三*' -o -iname '*restore3*' -o -iname '*recover3*' -o -iname '*aead*' \) 2>/dev/null | head -20

echo
echo "===== B. .opencode/tmp 全部脚本 + 删除动作证据 ====="
T=/mnt/f/AEAD/.opencode/tmp
echo "-- tmp 顶层文件（mtime/size/name）--"
find "$T" -maxdepth 1 -type f -printf '%TY-%m-%d_%TH:%TM  %8s  %f\n' 2>/dev/null | sort
echo "-- grep 删除动作（rm -rf / find -delete / git clean / trash / Remove-Item）--"
grep -rnE 'rm -rf|rm -f |find .*-delete|git clean|unlink|trash|shred|Remove-Item|DEL /' "$T" --include='*.sh' --include='*.ps1' --include='*.py' 2>/dev/null | head -50
echo "(空 = tmp 脚本内无删除动作)"

echo
echo "===== C. WSL bash history 里的清理/AEAD 命令 ====="
for h in /home/jay/.bash_history /root/.bash_history; do
  [ -r "$h" ] || continue
  echo "-- $h ($(wc -l < "$h") 行) --"
  grep -nE 'rm -rf|rm -f |find .*-delete|git clean|AEAD|aead|sp241|opencode' "$h" 2>/dev/null | tail -50
done
echo "(非交互 wsl -e bash -c 通常不记 history；脚本文件 B 才是主证据)"

echo
echo "===== D. 回收站完整枚举（不只 .chk，含 \$I/\$R）====="
RB='/mnt/f/$RECYCLE.BIN'
find "$RB" -maxdepth 3 2>/dev/null | head -40
echo "  total files=$(find "$RB" -type f 2>/dev/null | wc -l)"
echo "-- WSL trash --"
find /home/jay/.local/share/Trash -maxdepth 3 2>/dev/null | head -30
echo "-- Windows 用户级 opencode 存储 --"
find /mnt/c/Users/liulilte/AppData -maxdepth 4 -iname '*aead*' 2>/dev/null | head -20

echo
echo "===== E. 11-11 之后新建/改动的目录（可能我移走的副本）====="
find /home/jay /mnt/f -maxdepth 2 -type d -newermt '2026-11-11 00:00' 2>/dev/null \
  | grep -viE 'node_modules|\.cache|\.opencode' | head -40

echo
echo "===== F. F:\\AEAD 当前状态（确认刚重建的资产是否又被删）====="
ls -la /mnt/f/AEAD 2>&1
echo "-- .opencode 文件 --"
find /mnt/f/AEAD/.opencode -maxdepth 2 -type f -printf '%TY-%m-%d_%TH:%TM %8s %p\n' 2>/dev/null | sort | head -40

echo
echo "===== G. 全盘 sve2_kernels.c（文件名级，不 grep 内容）====="
find /mnt/f /home/jay -name 'sve2_kernels.c' 2>/dev/null | head
echo "(空 = 无含 SVE2 内核的副本)"
echo DONE

