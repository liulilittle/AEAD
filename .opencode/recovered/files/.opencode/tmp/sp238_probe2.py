import io, os, glob, re
ROOT = '/mnt/f/AEAD'
for name in ['test_aead_net', 'test_easy', 'test_pq_slhdsa_be']:
    print('=== %s' % name)
    # Find the CTest registration for it.
    regs = []
    for ct in glob.glob(os.path.join(ROOT, 'build*', 'tests', '**', 'CTestTestfile.cmake'),
                        recursive=True):
        s = io.open(ct, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'add_test\((%s)\s' % re.escape(name), s):
            regs.append(os.path.relpath(ct, ROOT))
    print('  ctest registrations: %d' % len(regs))
    for r in regs[:5]:
        print('     %s' % r)
    # Recorded anywhere?
    recs = []
    for lt in glob.glob(os.path.join(ROOT, 'build*', 'Testing', 'Temporary', 'LastTest.log')):
        s = io.open(lt, encoding='utf-8', errors='replace').read()
        if re.search(r'\d+/\d+ Test:\s*%s\b' % re.escape(name), s):
            recs.append(os.path.relpath(os.path.dirname(os.path.dirname(os.path.dirname(lt))), ROOT))
    print('  recorded in: %s' % (recs[:5] if recs else 'NOWHERE'))

