set -u
cd /mnt/f/AEAD || exit 1
for i in 1 2; do
  echo "== aarch64 attempt $i"
  bash scripts/qemu-cross-suite.sh --build-dir build-deliver-aarch64 \
      --log "build/sp218-aarch64-$i.log" 2>&1 | grep -E '^RESULT| - ' | head -8
  echo "  rc=${PIPESTATUS[0]}"
done
echo "== prior j8 log failure lines (for the record)"
grep -E '^ *[0-9]+ - ' .opencode/tmp/sp218-full-aarch64.log | head -10

