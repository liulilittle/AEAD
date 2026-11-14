cd /mnt/f/AEAD || exit 1
python3 scripts/assert-floor-headroom.py .opencode/tmp/sp217-warn.md \
    > .opencode/tmp/sp217-consumer-after.txt 2>&1
echo "doctor rc=$?"
tail -6 .opencode/tmp/sp217-consumer-after.txt
echo ====
python3 scripts/assert-floor-headroom.py build/perf-floor-gate/REPORT.md \
    > .opencode/tmp/sp217-consumer-real.txt 2>&1
echo "real rc=$?"
tail -3 .opencode/tmp/sp217-consumer-real.txt

