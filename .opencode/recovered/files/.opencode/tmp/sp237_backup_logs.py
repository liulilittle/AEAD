import io, os
ROOT = '/mnt/f/AEAD'
BK = os.path.join(ROOT, 'build', 'sp237-logs')
os.makedirs(BK, exist_ok=True)
trees = [
 'build-c0-san', 'build-deliver-aarch64', 'build-deliver-arm32',
 'build-deliver-loongarch64', 'build-deliver-mips64', 'build-deliver-ppc64le',
 'build-deliver-riscv64', 'build-deliver-s390x', 'build-la-lasx-nohw',
 'build-rv-rvv-nocpu', 'build-rv-sha', 'build-rv-zkn-nocpu',
 'build-sha-ppc64le', 'build-sha-s390x', 'build-ssl3-aarch64', 'build-sve2',
]
ok = 0
for t in trees:
    src = os.path.join(ROOT, t, 'Testing', 'Temporary', 'LastTest.log')
    if os.path.exists(src):
        dst = os.path.join(BK, t.replace('/', '_') + '.LastTest.log')
        data = io.open(src, 'rb').read()
        io.open(dst, 'wb').write(data)
        ok += 1
    else:
        print('MISSING: %s' % src)
print('backed up %d/%d LastTest.log files to %s' % (ok, len(trees), BK))

