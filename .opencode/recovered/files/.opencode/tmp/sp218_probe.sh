cd /mnt/f/AEAD/build-deliver-aarch64 || exit 1
export QEMU_CPU=max
echo "--- file:"
file tests/soft/test_soft_aes | head -2
echo "--- run test_soft_aes:"
qemu-aarch64 -L /usr/aarch64-linux-gnu -cpu max \
    ./tests/soft/test_soft_aes > /tmp/a1.out 2>&1
echo "rc=$?"
tail -3 /tmp/a1.out
echo "--- run test_api_core:"
qemu-aarch64 -L /usr/aarch64-linux-gnu -cpu max \
    ./tests/api/test_api_core > /tmp/a2.out 2>&1
echo "rc=$?"
tail -3 /tmp/a2.out

