import io, os

ROOT = '/mnt/f/AEAD'

edits = [
    ('scripts/sp5-tls-gate.sh',
     '    ctest --test-dir "${BUILD_DIR}" -R tls --output-on-failure \\\n        || fail "ctest failed"',
     '    ctest --test-dir "${BUILD_DIR}" -R tls --output-on-failure \\\n        || fail "ctest failed"\n    write_exclusions "$BUILD_DIR" \'tls\''),
    ('scripts/tls-legacy-gate.sh',
     '    ctest --test-dir "${BUILD_DIR}" -R \'tls|kdf|sp5|cxx|api_core\' \\\n    --output-on-failure || fail "ctest failed"',
     '    ctest --test-dir "${BUILD_DIR}" -R \'tls|kdf|sp5|cxx|api_core\' \\\n    --output-on-failure || fail "ctest failed"\n    write_exclusions "$BUILD_DIR" \'tls|kdf|sp5|cxx|api_core\''),
]

for fn, old, new in edits:
    p = os.path.join(ROOT, fn)
    s = io.open(p, encoding='utf-8', newline='').read()
    if old not in s:
        print('%s: ANCHOR NOT FOUND' % fn)
        continue
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('%s: helper call added' % fn)

