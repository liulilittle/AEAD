
















































def load_consumer():
    spec = importlib.util.spec_from_file_location('afh_under_test', CONSUMER)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def build_report(root, fp, bins, rows, floors):
    out = [
        '# synthetic floor-headroom report',
        '',
        '- generated: 2026-01-01T00:00:00+00:00',
        '- source root: `%s`' % root,
        '- cpu: `synthetic cpu`',
        '- measurement load: `before 0.00 0.00 0.00 / after 0.00 0.00 0.00 '
        '(1/5/15-min, nproc=1)`',
        '- kernel fingerprint: `v3:sha256:%s`' % fp,
    ]
    for name, sha, path in bins:
        out.append('- measured binary: `%s` sha256 `%s` at `%s`' % (name, sha, path))
    out += [
        '',
        '### 3.3 Performance',
        '',
        '| primitive | backend | cpb | floor | ratio | status | evidence |',
        '| --- | --- | ---: | ---: | ---: | --- | --- |',
    ]
    for prim, cpb, floor in rows:
        out.append('| `%s` | synthetic | %.6f | %.4f | %.4f | PASS | synthetic |'
                   % (prim, cpb, floor, cpb / floor))
    out += [
        '',
        '### Lower bounds used',
        '',
        '| primitive | floor (TSC cpb) | source / derivation | known gap |',
        '| --- | ---: | --- | --- |',
    ]
    for prim, floor, text in floors:
        out.append('| `%s` | %.4f | %s | no |' % (prim, floor, text))
    return '\n'.join(out) + '\n'


def main(argv):
    keep = '--keep' in argv
    verbose = '-v' in argv or '--verbose' in argv
    workdir = os.path.join(REPO, '.opencode', 'tmp', 'afh-selftest-%d' % os.getpid())
    if os.path.isdir(workdir):
        shutil.rmtree(workdir, ignore_errors=True)
    os.makedirs(workdir)

    consumer = load_consumer()
    real_fp = consumer.kernel_fingerprint(REPO)
    fakebin = os.path.join(workdir, 'fakebench')
    io.open(fakebin, 'wb').write(b'#!/bin/sh\necho synthetic\n')
    with open(fakebin, 'rb') as fh:
        fake_sha = hashlib.sha256(fh.read()).hexdigest()
    bins_ok = [('bench_x86', fake_sha, fakebin)]
    good_floor = [('ghash', 0.1048, DESIGN_TEXT)]
    bad_floor = [('ghash', 0.1048, UNSOURCED_TEXT)]

    cases = []

    def case(cid, why, text, path, want_rc, need, forbid=None):
        cases.append((cid, why, text, path, want_rc, need, forbid))

    # --- the verdict itself -------------------------------------------------
    case('observed-pass',
         'measured above the floor is a pass',
         build_report(REPO, real_fp, bins_ok, [('ghash', 0.2000, 0.1048)], good_floor),
         None, 0, 'RESULT: PASS', None)

    case('design-pass',
         'a floor above the measurement passes only when declared a design point',
         build_report(REPO, real_fp, bins_ok, [('ghash', 0.0900, 0.1048)], good_floor),
         None, 0, 'Design-point floors', None)

    case('unsourced-fail',
         'a floor above the measurement with no derivation MUST fail',
         build_report(REPO, real_fp, bins_ok, [('ghash', 0.0900, 0.1048)], bad_floor),
         None, 1, 'RESULT: FAIL', 'RESULT: PASS')

    # --- identity / freshness gates (SP182..SP186) --------------------------
    case('no-report-skip',
         'a missing report is a skip, not a failure',
         None, os.path.join(workdir, 'does-not-exist.md'), 77, 'RESULT: SKIP', None)

    fp_less = build_report(REPO, real_fp, bins_ok, [('ghash', 0.2, 0.1048)], good_floor)
    fp_less = '\n'.join(l for l in fp_less.split('\n')
                        if not l.startswith('- kernel fingerprint:')) + '\n'
    case('no-fingerprint-skip',
         'a report that cannot say which source it measured is skipped',
         fp_less, None, 77, 'RESULT: SKIP', None)

    old_ver = build_report(REPO, real_fp, bins_ok, [('ghash', 0.2, 0.1048)],
                           good_floor).replace('v3:sha256:', 'v2:sha256:', 1)
    case('old-version-skip',
         'an older fingerprint algorithm is skipped rather than called stale',
         old_ver, None, 77, 'kernel fingerprint v2', 'the report is stale')

    no_cpu = '\n'.join(l for l in build_report(
        REPO, real_fp, bins_ok, [('ghash', 0.2, 0.1048)], good_floor).split('\n')
        if not l.startswith('- cpu:')) + '\n'
    case('no-conditions-skip',
         'a report that hides its measurement conditions is skipped (SP186)',
         no_cpu, None, 77, 'conditions', None)

    no_bins = '\n'.join(l for l in build_report(
        REPO, real_fp, bins_ok, [('ghash', 0.2, 0.1048)], good_floor).split('\n')
        if not l.startswith('- measured binary:')) + '\n'
    case('no-binaries-skip',
         'a report that cannot name its producer is skipped (SP184)',
         no_bins, None, 77, 'binaries', None)

    stale = build_report(REPO, 'a' * 64, bins_ok, [('ghash', 0.2, 0.1048)],
                         good_floor)
    case('stale-fail',
         'a fingerprint that does not match the tree fails',
         stale, None, 1, 'the report is stale', 'RESULT: PASS')

    gone = [('bench_x86', fake_sha, os.path.join(workdir, 'vanished-bench'))]
    case('producer-missing-fail',
         'a recorded producer that no longer exists fails',
         build_report(REPO, real_fp, gone, [('ghash', 0.2, 0.1048)], good_floor),
         None, 1, 'different producer', 'RESULT: PASS')

    changed = [('bench_x86', 'b' * 64, fakebin)]
    case('producer-changed-fail',
         'a recorded producer with a different hash fails',
         build_report(REPO, real_fp, changed, [('ghash', 0.2, 0.1048)], good_floor),
         None, 1, 'different producer', 'RESULT: PASS')

    # A synthetic source root containing an unclassified extension: the
    # fingerprint must refuse to guess rather than silently omit it (SP183).
    synth_root = os.path.join(workdir, 'synthroot')
    os.makedirs(os.path.join(synth_root, 'src'))
    io.open(os.path.join(synth_root, 'src', 'thing.c'), 'w').write('int x;\n')
    io.open(os.path.join(synth_root, 'src', 'thing.xx'), 'w').write('mystery\n')
    case('unclassified-ext-fail',
         'an unknown file type in the fingerprint scope is a loud failure (SP183)',
         build_report(synth_root, 'c' * 64, bins_ok, [('ghash', 0.2, 0.1048)],
                      good_floor),
         None, 2, 'cannot fingerprint the source tree', 'RESULT: PASS')

    failures = 0
    for cid, why, text, path, want_rc, need, forbid in cases:
        if path is None:
            path = os.path.join(workdir, cid + '.md')
        if text is not None:
            io.open(path, 'w', encoding='utf-8', newline='\n').write(text)
        proc = subprocess.run([sys.executable, CONSUMER, path],
