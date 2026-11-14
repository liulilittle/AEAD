set -u
for a in ppc64le loongarch64 mips64; do
  bash /mnt/f/AEAD/.opencode/tmp/sp218_one.sh "$a"
  echo
done

