set -u
cd /mnt/f/AEAD/build-deliver-loongarch64 || exit 1
for t in tests/smoke/test_smoke tests/soft/test_soft_aes tests/sp4/test_sp4_decrypt; do
    printf '%-32s ' "$t"
    qemu-loongarch64 -L /usr/loongarch64-linux-gnu -cpu la132 "$t" \
        > "/mnt/f/AEAD/.opencode/tmp/sp223-la132-$(basename "$t").out" 2>&1
    echo "rc=$?"
done
echo "--- what HWCAP does la132 report?"
cat > /tmp/hw.c <<'EOF'
#include <stdio.h>
#include <sys/auxv.h>
int main(void){
  unsigned long h = getauxval(AT_HWCAP);
  printf("HWCAP=%#lx LSX_bit=%d LASX_bit=%d\n", h,
         (int)((h >> 4) & 1), (int)((h >> 5) & 1));
  return 0;
}
EOF
cp /tmp/hw.c /mnt/f/AEAD/.opencode/tmp/sp223_hw.c
loongarch64-linux-gnu-gcc -O2 /mnt/f/AEAD/.opencode/tmp/sp223_hw.c \
    -o /mnt/f/AEAD/.opencode/tmp/sp223_hw 2>&1 | head -3
for cpu in la132 la464; do
    printf '%-8s ' "$cpu"
    qemu-loongarch64 -L /usr/loongarch64-linux-gnu -cpu "$cpu" \
        /mnt/f/AEAD/.opencode/tmp/sp223_hw 2>&1 | head -1
done

