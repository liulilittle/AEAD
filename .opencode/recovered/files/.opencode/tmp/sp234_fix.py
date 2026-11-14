import io, os, time
ROOT = '/mnt/f/AEAD'
BK = os.path.join(ROOT, '.opencode/backups')
os.makedirs(BK, exist_ok=True)
ts = time.strftime('%Y%m%d-%H%M%S')

def fix(rel, edits):
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', newline='').read()
    for old, new in edits:
        n = s.count(old)
        if n != 1:
            print('SKIP %s: %d occurrences of %r' % (rel, n, old[:70]))
            return
        s = s.replace(old, new)
    bkp = os.path.join(BK, os.path.basename(rel) + '.%s.sp234' % ts)
    io.open(bkp, 'w', encoding='utf-8', newline='').write(
        io.open(p, encoding='utf-8', newline='').read())
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('OK   %s -> %s' % (rel, os.path.basename(bkp)))

# 1. aead-mutation.sh -- add ROOT, move TMP
fix('scripts/aead-mutation.sh', [
 ('cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1',
  'cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1\nROOT=$(pwd)'),
 ('TMP=$(mktemp -d) || exit 1',
  'mkdir -p "$ROOT/.opencode/tmp"\nTMP=$(mktemp -d "$ROOT/.opencode/tmp/aead-mutation.XXXXXX") || exit 1'),
])

# 2. digest-mutation.sh
fix('scripts/digest-mutation.sh', [
 ('cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1',
  'cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1\nROOT=$(pwd)'),
 ('TMP=$(mktemp -d)',
  'mkdir -p "$ROOT/.opencode/tmp"\nTMP=$(mktemp -d "$ROOT/.opencode/tmp/digest-mutation.XXXXXX")'),
])

# 3. gen-vectors.sh
fix('scripts/gen-vectors.sh', [
 ('tmp=$(mktemp -d)',
  'mkdir -p "$ROOT/.opencode/tmp"\ntmp=$(mktemp -d "$ROOT/.opencode/tmp/gen-vectors.XXXXXX")'),
])

# 4. oracle-diff.sh
fix('scripts/oracle-diff.sh', [
 ('tmp=$(mktemp -d)',
  'mkdir -p "$ROOT/.opencode/tmp"\ntmp=$(mktemp -d "$ROOT/.opencode/tmp/oracle-diff.XXXXXX")'),
])

# 5. qemu-matrix.sh
fix('scripts/qemu-matrix.sh', [
 ('ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"',
  'ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"\nmkdir -p "${ROOT_DIR}/.opencode/tmp"'),
 ('    tmp_err="$(mktemp)"\n    tmp_out="$(mktemp)"',
  '    tmp_err="$(mktemp "${ROOT_DIR}/.opencode/tmp/qemu-matrix.XXXXXX")"\n'
  '    tmp_out="$(mktemp "${ROOT_DIR}/.opencode/tmp/qemu-matrix.XXXXXX")"'),
])

# 6. qemu-smoke.sh
fix('scripts/qemu-smoke.sh', [
 ('ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"',
  'ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"\nmkdir -p "${ROOT_DIR}/.opencode/tmp"'),
 ('    out="$(mktemp)"; err="$(mktemp)"',
  '    out="$(mktemp "${ROOT_DIR}/.opencode/tmp/qemu-smoke.XXXXXX")"\n'
  '    err="$(mktemp "${ROOT_DIR}/.opencode/tmp/qemu-smoke.XXXXXX")"'),
])

# 7. ssl3-interop.sh
fix('scripts/ssl3-interop.sh', [
 ('WORK="$(mktemp -d)"',
  'mkdir -p "$ROOT/.opencode/tmp"\nWORK="$(mktemp -d "$ROOT/.opencode/tmp/ssl3-interop.XXXXXX")"'),
])

# 8. tls12-resume-interop.sh -- add ROOT
fix('scripts/tls12-resume-interop.sh', [
 ('HERE="$(cd "$(dirname "$0")" && pwd)"',
  'HERE="$(cd "$(dirname "$0")" && pwd)"\nROOT="$(cd "$HERE/.." && pwd)"'),
 ('WORK="$(mktemp -d)"',
  'mkdir -p "$ROOT/.opencode/tmp"\nWORK="$(mktemp -d "$ROOT/.opencode/tmp/tls12-resume.XXXXXX")"'),
])

