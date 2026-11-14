import io
import os
import shutil
import sys

ROOT = '/mnt/f/AEAD'
BK = ROOT + '/.opencode/backups'

patches = []

patches.append(('scripts/backend-gate-selftest.sh', [
    ('cd /mnt/f/AEAD || exit 1\n\nW=/tmp/backend-gate\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n\n'
     'W="$ROOT/.opencode/tmp/backend-gate"\n'),
    ('echo "\\$ scripts/qemu-verify-backend.sh --binary /tmp/backend-gate/test_probe'
     ' --lib /nonexistent.a --log-dir /tmp/backend-gate/log"',
     'echo "\\$ scripts/qemu-verify-backend.sh --binary '
     '$ROOT/.opencode/tmp/backend-gate/test_probe'
     ' --lib /nonexistent.a'
     ' --log-dir $ROOT/.opencode/tmp/backend-gate/log"'),
]))

patches.append(('scripts/qemu-sigill-selftest.sh', [
    ('cd /mnt/f/AEAD || exit 1\n\nPROBE_DIR=/tmp/sigill\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n\n'
     'PROBE_DIR="$ROOT/.opencode/tmp/sigill"\n'),
    ('echo "\\$ scripts/qemu-matrix.sh --native-build /tmp/sigill'
     ' --arm-build /nonexistent --backends soft --only isa"',
     'echo "\\$ scripts/qemu-matrix.sh --native-build $PROBE_DIR'
     ' --arm-build /nonexistent --backends soft --only isa"'),
    ("printf 'test_isa_probe qemu64,Nehalem\\n' > /tmp/sigill.expect",
     "printf 'test_isa_probe qemu64,Nehalem\\n' > \"$PROBE_DIR.expect\""),
    ('echo "\\$ AEAD_QEMU_EXPECT=/tmp/sigill.expect scripts/qemu-matrix.sh'
     ' --native-build /tmp/sigill --arm-build /nonexistent'
     ' --backends soft --only isa"',
     'echo "\\$ AEAD_QEMU_EXPECT=$PROBE_DIR.expect scripts/qemu-matrix.sh'
     ' --native-build $PROBE_DIR --arm-build /nonexistent'
     ' --backends soft --only isa"'),
    ('AEAD_QEMU_EXPECT=/tmp/sigill.expect \\\n',
     'AEAD_QEMU_EXPECT="$PROBE_DIR.expect" \\\n'),
    ('echo "\\$ scripts/qemu-verify-backend.sh --binary /tmp/sigill/test_isa_probe'
     ' --lib /nonexistent.a --cpu max"',
     'echo "\\$ scripts/qemu-verify-backend.sh --binary'
     ' $PROBE_DIR/test_isa_probe --lib /nonexistent.a --cpu max"'),
    ('    --lib /nonexistent.a --cpu max --log-dir /tmp/sigill/verify\n',
     '    --lib /nonexistent.a --cpu max --log-dir "$PROBE_DIR/verify"\n'),
]))

patches.append(('scripts/qemu-refused-selftest.sh', [
    ('cd /mnt/f/AEAD || exit 1\n\nW=/tmp/refused-probe\n',
     'cd /mnt/f/AEAD || exit 1\n'
     'ROOT=/mnt/f/AEAD\n'
     'mkdir -p "$ROOT/.opencode/tmp"\n\n'
     'W="$ROOT/.opencode/tmp/refused-probe"\n'),
]))

patches.append(('scripts/thread-safety.sh', [
    ('cd "$ROOT" || exit 1\n',
     'cd "$ROOT" || exit 1\nmkdir -p "$ROOT/.opencode/tmp"\n'),
    ('-o /tmp/tsan_probe.$$ >/dev/null 2>&1',
     '-o "$ROOT/.opencode/tmp/tsan_probe.$$" >/dev/null 2>&1'),
    ('rm -f /tmp/tsan_probe.$$', 'rm -f "$ROOT/.opencode/tmp/tsan_probe.$$"'),
    ('> /tmp/tsan_cfg.log 2>&1', '> "$ROOT/.opencode/tmp/tsan_cfg.log" 2>&1'),
    ('see /tmp/tsan_cfg.log', 'see .opencode/tmp/tsan_cfg.log'),
    ('> /tmp/tsan_build.log 2>&1', '> "$ROOT/.opencode/tmp/tsan_build.log" 2>&1'),
    ('see /tmp/tsan_build.log', 'see .opencode/tmp/tsan_build.log'),
    ('"$BIN" > /tmp/tsan_run.log 2>&1',
     '"$BIN" > "$ROOT/.opencode/tmp/tsan_run.log" 2>&1'),
    ('tail -4 /tmp/tsan_run.log', 'tail -4 "$ROOT/.opencode/tmp/tsan_run.log"'),
    ("sed -n '/WARNING: ThreadSanitizer/,/^SUMMARY/p' /tmp/tsan_run.log",
     "sed -n '/WARNING: ThreadSanitizer/,/^SUMMARY/p' "
     '"$ROOT/.opencode/tmp/tsan_run.log"'),
    ('echo "RESULT: FAIL (exit $RC; full log /tmp/tsan_run.log)"',
     'echo "RESULT: FAIL (exit $RC; full log .opencode/tmp/tsan_run.log)"'),
]))

patches.append(('scripts/tls1011-interop.sh', [
    ('WORK=$(mktemp -d /tmp/t1011.XXXXXX)',
     'WORK=$(mktemp -d "$ROOT/.opencode/tmp/t1011.XXXXXX")'),
]))

patches.append(('scripts/tls1011-extra-interop.sh', [
    ('WORK=$(mktemp -d /tmp/t1011-extra.XXXXXX)',
     'WORK=$(mktemp -d "$ROOT/.opencode/tmp/t1011-extra.XXXXXX")'),
]))

for rel, subs in patches:
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', newline='').read()
    for old, new in subs:
        if old not in s:
            print('MISS  %s :: %r' % (rel, old[:70]))
            sys.exit(1)
        s = s.replace(old, new, 1)
    shutil.copyfile(p, os.path.join(BK, os.path.basename(rel) + '.sp227b'))
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('OK    %s' % rel)

print('patched %d scripts' % len(patches))

