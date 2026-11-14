#!/usr/bin/env bash
set -u
ISO=/home/jay/audit-a-iso
BD=/home/jay/audit-a-build
rm -rf "$ISO" "$BD"
mkdir -p "$ISO"
rsync -a /mnt/f/AEAD/CMakeLists.txt /mnt/f/AEAD/src /mnt/f/AEAD/include /mnt/f/AEAD/tests /mnt/f/AEAD/scripts /mnt/f/AEAD/docs /mnt/f/AEAD/cmake "$ISO/"
ln -s /mnt/f/AEAD/tests/vectors "$ISO/tests/vectors"
echo RSYNC_DONE
cmake -S "$ISO" -B "$BD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=ON >/home/jay/cfg.log 2>&1
echo "CFG=$?"
# build only what we need; NOT bench_x86, NOT test_x86_backend
cmake --build "$BD" -j 32 --target bench_digest test_digest_kat test_soft_aes >/home/jay/build.log 2>&1
echo "BUILD=$?"
ls "$BD/tests/digest/bench_digest" "$BD/tests/digest/test_digest_kat" "$BD/tests/soft/test_soft_aes" >/dev/null 2>&1 && echo TARGETS_OK
# make bench_x86 unbuildable (rename source after configure)
mv "$ISO/tests/x86/bench_x86.c" "$ISO/tests/x86/bench_x86.c.disabled"
echo "bench_x86 source disabled"
# confirm it cannot build
cmake --build "$BD" --target bench_x86 >/home/jay/bx.log 2>&1
echo "bench_x86 build rc=$? (expect nonzero)"
