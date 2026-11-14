set -u
cd /mnt/f/AEAD || exit 1
for a in mips64 ppc64le loongarch64 aarch64 riscv64; do
  echo "== $a"
  ( cd "build-deliver-$a" && ctest -V -R 'soft_aes' 2>&1 | sed -n '/Test command:/p' | head -1 )
  file "build-deliver-$a/tests/soft/test_soft_aes" | sed 's/.*: //' | cut -c1-90
done
