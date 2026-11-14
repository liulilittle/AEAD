cd /mnt/f/AEAD/build-deliver-s390x || exit 1
ctest -V -R '^test_soft_aes$' 2>&1 | grep -E 'Test command|qemu|harness:|tests passed' | head -6

