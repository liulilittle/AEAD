import io, os, re, subprocess

ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
BUILD = os.path.join(ROOT, 'build')

# Collect every script under scripts/.
scripts = []
for dirpath, dirnames, filenames in os.walk(SCRIPTS):
    dirnames[:] = [d for d in dirnames if d != '__pycache__']
    for fn in sorted(filenames):
        if fn.endswith(('.sh', '.py')):
            scripts.append(os.path.join(dirpath, fn))
scripts.sort()

# Evidence corpus: every file in build/ whose name suggests a run log, plus
# the whole build tree's filenames (cheap: names only, not contents).
evidence_names = []
for dirpath, dirnames, filenames in os.walk(BUILD):
    for fn in filenames:
        evidence_names.append(fn.lower())
evidence_blob = '\n'.join(evidence_names)

# Also grep the content of top-level build/*.log for script mentions, which
# catches runs whose output file does not carry the script name.
log_blob = []
for fn in os.listdir(BUILD):
    if fn.endswith('.log') or fn.endswith('.txt') or fn.endswith('.md'):
        p = os.path.join(BUILD, fn)
        try:
            if os.path.getsize(p) > 8_000_000:
                continue
            log_blob.append(io.open(p, encoding='utf-8', errors='replace').read())
        except Exception:
            pass
log_blob = '\n'.join(log_blob)
corpus = evidence_blob + '\n' + log_blob

rows = []
for p in scripts:
    rel = os.path.relpath(p, ROOT).replace('\\', '/')
    base = os.path.basename(p)
    stem = base.rsplit('.', 1)[0]
    # Count distinct evidence mentions.
    hits_name = corpus.count(base)
    hits_stem = corpus.count(stem)
    # Classify.
    selftest = bool(re.search(r'selftest|self-test', base, re.I)) or \
               bool(re.search(r'--selftest', io.open(p, encoding='utf-8', errors='replace').read()[:4000]))
    if hits_name > 0 or hits_stem > 0:
        cls = 'EVIDENCED'
    elif selftest:
        cls = 'SELFTEST-ONLY'
    else:
        cls = 'NEVER-RUN'
    rows.append((cls, rel, hits_name, hits_stem, selftest))

order = {'NEVER-RUN': 0, 'SELFTEST-ONLY': 1, 'EVIDENCED': 2}
rows.sort(key=lambda r: (order[r[0]], r[1]))

counts = {}
for r in rows:
    counts[r[0]] = counts.get(r[0], 0) + 1
print('TOTAL %d scripts under scripts/' % len(rows))
for k in ('NEVER-RUN', 'SELFTEST-ONLY', 'EVIDENCED'):
    print('  %-13s %d' % (k, counts.get(k, 0)))
print()
print('=== NEVER-RUN (no mention in build/ file names or top-level logs)')
for r in rows:
    if r[0] == 'NEVER-RUN':
        print('  %s' % r[1])
print()
print('=== SELFTEST-ONLY (name says selftest, or no evidence)')
for r in rows:
    if r[0] == 'SELFTEST-ONLY':
        print('  %s' % r[1])

