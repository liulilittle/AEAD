set -u
cd /mnt/f/AEAD || exit 1
mkdir -p .opencode/backups/sp219
for f in aesni_seed.c camellia_gfni512.c md5_avx2.c sm3_avx2.c \
         seed_gfni_body.inc rc2_body.inc idea_avx2.c idea_avx512.c \
         rc2_avx2.c rc4_avx2.c; do
    cp "src/x86/$f" ".opencode/backups/sp219/$f.sp219-after"
done
ls .opencode/backups/sp219 | wc -l
echo "--- constant-integer errors:"
grep -E 'must be a constant integer' .opencode/tmp/sp219-clang.log \
    | sed -E 's|^/mnt/f/AEAD/||' | head -6

