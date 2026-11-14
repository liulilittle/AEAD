import io
import os
import shutil
import sys

ROOT = '/mnt/f/AEAD'
BK = ROOT + '/.opencode/backups'
os.makedirs(BK, exist_ok=True)

# (path, [(old, new), ...])
patches = []

patches.append(('scripts/check-missing.sh', [
    ('cd "$(dirname "$0")/.." || exit 1\n',
     'cd "$(dirname "$0")/.." || exit 1\n'
     'ROOT="$(pwd)"\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n'),
    ('| sort -u > /tmp/defined.txt',
     '| sort -u > "$ROOT/.opencode/tmp/defined.txt"'),
    ('| comm -23 - /tmp/defined.txt',
     '| comm -23 - "$ROOT/.opencode/tmp/defined.txt"'),
    ('done | tee /tmp/missing.txt',
     'done | tee "$ROOT/.opencode/tmp/missing.txt"'),
    ('echo "---- missing count: $(wc -l < /tmp/missing.txt)"',
     'echo "---- missing count: $(wc -l < "$ROOT/.opencode/tmp/missing.txt")"'),
]))

patches.append(('scripts/backend-gate-selftest.sh', [
    ('cd /mnt/f/AEAD || exit 1\n\nW=/tmp/backend-gate\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n\n'
     'W="$ROOT/.opencode/tmp/backend-gate"\n'),
    ('echo "\\$ scripts/qemu-verify-backend.sh --binary /tmp/backend-gate/test_probe'
     ' --lib /nonexistent.a --log-dir /tmp/backend-gate/log"',
     'echo "\\$ scripts/qemu-verify-backend.sh --binary '
     '"$ROOT/.opencode/tmp/backend-gate/test_probe"'
     ' --lib /nonexistent.a'
     ' --log-dir "$ROOT/.opencode/tmp/backend-gate/log"'),
]))

patches.append(('scripts/digest-ship-check.sh', [
    ('cd /mnt/f/AEAD || exit 1\nOUT=/tmp/digest-ship-obj\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n'
     'OUT="$ROOT/.opencode/tmp/digest-ship-obj"\n'),
]))

patches.append(('scripts/install-consume.sh', [
    ('PREFIX="$ROOT/.opencode/tmp/install-consume"\n',
     'PREFIX="$ROOT/.opencode/tmp/install-consume"\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n'),
    ('> /tmp/ic_cfg.log 2>&1', '> "$ROOT/.opencode/tmp/ic_cfg.log" 2>&1'),
    ('see /tmp/ic_cfg.log', 'see .opencode/tmp/ic_cfg.log'),
    ('> /tmp/ic_build.log 2>&1', '> "$ROOT/.opencode/tmp/ic_build.log" 2>&1'),
    ('see /tmp/ic_build.log', 'see .opencode/tmp/ic_build.log'),
    ('> /tmp/ic_inst.log 2>&1', '> "$ROOT/.opencode/tmp/ic_inst.log" 2>&1'),
    ('see /tmp/ic_inst.log', 'see .opencode/tmp/ic_inst.log'),
    ('> /tmp/ic_consumer.log 2>&1',
     '> "$ROOT/.opencode/tmp/ic_consumer.log" 2>&1'),
    ('see /tmp/ic_consumer.log', 'see .opencode/tmp/ic_consumer.log'),
    ('sed -n \'1,40p\' /tmp/ic_consumer.log',
     'sed -n \'1,40p\' "$ROOT/.opencode/tmp/ic_consumer.log"'),
    ('> /tmp/ic_cbuild.log 2>&1', '> "$ROOT/.opencode/tmp/ic_cbuild.log" 2>&1'),
    ('see /tmp/ic_cbuild.log', 'see .opencode/tmp/ic_cbuild.log'),
    ('sed -n \'1,40p\' /tmp/ic_cbuild.log',
     'sed -n \'1,40p\' "$ROOT/.opencode/tmp/ic_cbuild.log"'),
    ('> /tmp/ic_run.log 2>&1', '> "$ROOT/.opencode/tmp/ic_run.log" 2>&1'),
    ('see /tmp/ic_run.log', 'see .opencode/tmp/ic_run.log'),
    ('sed -n \'1,40p\' /tmp/ic_run.log',
     'sed -n \'1,40p\' "$ROOT/.opencode/tmp/ic_run.log"'),
    ("grep -E 'tests passed|tests failed' /tmp/ic_run.log",
     "grep -E 'tests passed|tests failed' \"$ROOT/.opencode/tmp/ic_run.log\""),
]))

patches.append(('scripts/install-consume-selftest.sh', [
    ('cd /mnt/f/AEAD || exit 1\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n'),
    ('bash scripts/install-consume.sh > /tmp/ic_neg.log 2>&1',
     'bash scripts/install-consume.sh > "$ROOT/.opencode/tmp/ic_neg.log" 2>&1'),
]))

patches.append(('scripts/qemu-sigill-selftest.sh', [
    ('cd /mnt/f/AEAD || exit 1\n\nPROBE_DIR=/tmp/sigill\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n\n'
     'PROBE_DIR="$ROOT/.opencode/tmp/sigill"\n'),
    ("printf 'test_isa_probe qemu64,Nehalem\\n' > /tmp/sigill.expect",
     "printf 'test_isa_probe qemu64,Nehalem\\n' > \"$PROBE_DIR.expect\""),
    ('AEAD_QEMU_EXPECT=/tmp/sigill.expect scripts/qemu-matrix.sh',
     'AEAD_QEMU_EXPECT="$PROBE_DIR.expect" scripts/qemu-matrix.sh'),
]))

for rel, subs in patches:
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', newline='').read()
    orig = s
    for old, new in subs:
        if old not in s:
            print('MISS  %s :: %r' % (rel, old[:60]))
            sys.exit(1)
        s = s.replace(old, new, 1)
    stamp = 'sp227'
    shutil.copyfile(p, os.path.join(BK, os.path.basename(rel) + '.' + stamp))
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('OK    %s (%d bytes -> %d)' % (rel, len(orig), len(s)))

print('patched %d scripts' % len(patches))

