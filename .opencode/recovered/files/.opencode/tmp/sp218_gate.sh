set -u
cd /mnt/f/AEAD || exit 1
for a in ppc64le loongarch64 mips64 riscv64 s390x; do
  echo "================ $a"
  ( cd "build-deliver-$a" && timeout 400 ctest -j1 --output-on-failure \
      -R 'digest_gate|sp4_kat|sp4_decrypt|backend_reachability|aead_backend_parity' ) \
      > ".opencode/tmp/sp218-gate-$a.log" 2>&1
  echo "rc=$?"
  grep -E 'Test +#[0-9]+|tests passed|tests failed' ".opencode/tmp/sp218-gate-$a.log" \
      | sed 's/^ *//' | head -12
done

