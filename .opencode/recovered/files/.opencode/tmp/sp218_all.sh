set -u
cd /mnt/f/AEAD || exit 1
rc_all=0
for a in riscv64 ppc64le loongarch64 mips64 aarch64; do
  bash scripts/qemu-cross-suite.sh --build-dir "build-deliver-$a" \
      --log "build/sp218-suite-$a.log" 2>&1 | grep -E '^RESULT|^== '
  r=${PIPESTATUS[0]}
  echo "  rc=$r"
  [ "$r" -eq 0 ] || rc_all=1
  echo
done
echo "OVERALL rc=$rc_all"

