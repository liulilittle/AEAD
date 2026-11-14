#!/usr/bin/env bash
# Phase 1 续：读「恢复三」日志与恢复脚本；查源树是否被 mv 到别处。
# 每个 find 加 timeout 防止 9p 卡死。Read-only.
set +e
T=/mnt/f/AEAD/.opencode/tmp

echo "===== A. restore3.log / y2-restore2.log / 所有 restore*.log 内容 ====="
for f in /home/jay/restore3.log /home/jay/y2-restore2.log /home/jay/restore2.log /home/jay/restore1.log /mnt/f/clua/.build-arm64/logs/build_restore.log; do
  [ -r "$f" ] || continue
  echo "----- $f ($(wc -l < "$f") lines, $(wc -c < "$f") bytes, mtime=$(stat -c %y "$f" 2>/dev/null)) -----"
  head -60 "$f" 2>/dev/null
  echo
done

echo "===== B. /home/jay 下所有 *.log 含 AEAD / rm / mv / F:\\\\AEAD 的 ====="
timeout 30 grep -rlniE 'AEAD|/mnt/f/AEAD|F:\\AEAD|rm -rf|mv .*AEAD' /home/jay --include='*.log' 2>/dev/null | head -20
echo "-- 命中行（前 40）--"
timeout 30 grep -rniE 'AEAD|/mnt/f/AEAD|F:\\AEAD' /home/jay --include='*.log' 2>/dev/null | head -40

echo
echo "===== C. tctp 恢复脚本 v_recover3.sh / v_restore*.sh 内容（找 AEAD 引用）====="
for f in /mnt/f/tctp/.opencode/tmp/v_recover3.sh /mnt/f/tctp/.opencode/tmp/v_restore_backups.sh /mnt/f/tctp/.opencode/tmp/v_restore_diag3.sh; do
  [ -r "$f" ] || continue
  echo "----- $f -----"; head -50 "$f" 2>/dev/null; echo
done
echo "-- 全部 v_restore/v_recover 脚本中提及 AEAD 的 --"
timeout 30 grep -rlniE 'AEAD' /mnt/f/tctp/.opencode/tmp /mnt/f/crpc/.opencode/tmp /mnt/f/clua 2>/dev/null | head -20

echo
echo "===== D. 这些异项目目录里是否藏了 AEAD 源树（11-11 后 mv 目标）====="
for base in /mnt/f/clua /mnt/f/crpc /mnt/f/il2cpp /mnt/f/rtsc /mnt/f/tctp; do
  [ -d "$base" ] || continue
  n=$(timeout 20 find "$base" -maxdepth 2 -type d \( -iname '*aead*' -o -iname '*sve2*' -o -iname '*sha256*' \) 2>/dev/null | head -5)
  echo "  $base : ${n:-no aead-ish dir}"
done

echo
echo "===== E. F: 根目录全貌（含隐藏，11-11 后新建优先）====="
timeout 30 ls -la /mnt/f 2>/dev/null | head -60
echo "-- F: 根下 11-11 12:00 后新建的顶层条目 --"
timeout 30 find /mnt/f -maxdepth 1 -newermt '2026-11-11 12:00' -printf '%TY-%m-%d_%TH:%TM  %y  %p\n' 2>/dev/null | sort | head -40

echo
echo "===== F. 全盘大压缩包/tar（源树可能被打包移走，有界）====="
timeout 40 find /mnt/f /home/jay /mnt/c/Users/liulilte -maxdepth 3 -type f \
  \( -iname '*.tar' -o -iname '*.tar.gz' -o -iname '*.tgz' -o -iname '*.zip' -o -iname '*.7z' -o -iname '*.bak' -o -iname '*.bundle' \) \
  -size +1M -printf '%TY-%m-%d_%TH:%TM %10s %p\n' 2>/dev/null | sort -r | head -30
echo "(空 = 无大归档)"

echo
echo "===== G. 是否有 11-11 后新建的含 src/include/CMakeLists.txt 的大目录（mv 目标）====="
timeout 60 find /mnt/f /home/jay -maxdepth 2 -type d -newermt '2026-11-11 12:00' 2>/dev/null | while read d; do
  [ -d "$d/src" ] && [ -f "$d/CMakeLists.txt" ] && echo "  CANDIDATE: $d (files=$(timeout 10 find "$d" -type f 2>/dev/null | wc -l))"
done | head -20
echo "(空 = 无可疑 mv 目标)"

echo
echo "===== H. Windows 卷影/文件历史（PowerShell，完整输出）====="
echo DONE

