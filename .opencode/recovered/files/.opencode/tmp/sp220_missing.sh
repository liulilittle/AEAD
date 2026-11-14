set -u
cd /mnt/f/AEAD/build-c0-san || exit 1
# The full run was cut by the tool timeout at 117/118; find the test that did
# not report and run just it, then get a complete summary from a second pass
# limited to the tests that have no "Passed" line yet (cheap because the rest
# were already executed in this build tree).
ctest --show-only=json-v1 > /mnt/f/AEAD/.opencode/tmp/sp220-tests.json 2>/dev/null
python3 - <<'PY'
import io, json, re
tests = json.load(io.open('/mnt/f/AEAD/.opencode/tmp/sp220-tests.json'))['tests']
names = {t['name'] for t in tests}
log = io.open('/mnt/f/AEAD/.opencode/tmp/sp220-san-ctest.log', encoding='utf-8', errors='replace').read()
done = set()
for m in re.finditer(r'Test\s+#\d+:\s+(\S+)\s+\.+\s+(Passed|Failed|\*\*\*)', log):
    done.add(m.group(1))
# also the "1/118 Test #..." form
for m in re.finditer(r'^\s*\d+/\d+ Test\s+#\d+:\s+(\S+)', log, re.M):
    done.add(m.group(1))
missing = sorted(names - done)
print('total', len(names), 'reported', len(done), 'missing', len(missing))
for n in missing:
    print('  MISSING', n)
io.open('/mnt/f/AEAD/.opencode/tmp/sp220-missing.txt', 'w',
        encoding='utf-8').write('\n'.join(missing))
PY

