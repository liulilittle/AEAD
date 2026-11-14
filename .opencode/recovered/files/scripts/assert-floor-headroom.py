











































import io
import os
import re
import sys

ROW = re.compile(
    r'^\|\s*`?([a-z0-9-]+)`?\s*\|\s*([a-z0-9()\-]+)\s*\|\s*'
    r'([0-9.]+)\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|\s*([^|]+?)\s*\|'
)
FLOOR_ROW = re.compile(r'^\|\s*`?([a-z0-9-]+)`?\s*\|\s*([0-9.]+)\s*\|\s*(.*?)\s*\|\s*(?:yes|no)\s*\|\s*$')


def parse_measurements(path):
    """Rows of (primitive, measured cpb, floor, status) from the results table."""
    text = io.open(path, encoding='utf-8', errors='replace').read()
    rows = []
    for line in text.split('\n'):
        m = ROW.match(line)
        if not m:
            continue
        prim, backend, cpb, floor, ratio, status = m.groups()
        if status.startswith(('PASS', 'KNOWN-GAP', 'FAIL', 'SKIP')):
            rows.append((prim, float(cpb), float(floor), status.strip()))
    return rows


FINGERPRINT_RE = re.compile(
    r'^- kernel fingerprint: `v(\d+):sha256:([0-9a-f]{64})`\s*$', re.M)

# SP183: the scope of the fingerprint.  Must match KERNEL_FP_SCOPE,
# KERNEL_FP_CODE_EXT and KERNEL_FP_SKIP_EXT in perf-floor-gate.sh, together
# with the "scope vN ..." line fed into the hash.
#
# v3 exists because v2 still only collected *.c and *.h: src/x86/*_body.inc are
# kernel bodies included by the .c files, and include/aead/aead_tls_suites.inc
# is a compile-time table, so editing them changed the shipped code without
# changing the digest.  The file set is now an extension allowlist, and an
# extension in neither list is a hard error rather than a silent omission.
FINGERPRINT_VERSION = 3
FINGERPRINT_SCOPE = ('src', 'include')
FINGERPRINT_CODE_EXT = ('c', 'h', 'inc', 'inl', 'hpp', 'hxx', 'cpp', 'cc',
                        'cxx', 'S', 's', 'asm')
FINGERPRINT_SKIP_EXT = ('md', 'txt', 'rst', 'json', 'yml', 'yaml', 'png',
                        'svg', 'jpg', 'pdf')


CONDITIONS_RES = (
    re.compile(r'^- cpu: `([^`]*)`\s*$', re.M),
    re.compile(r'^- measurement load: `([^`]*)`\s*$', re.M),
)


def parse_conditions(path):
    """The (cpu, load) strings the report says it measured under, or Nones.

    SP186: the floors are uarch-specific and cpb is load-sensitive, so a
    verdict without its conditions cannot be audited afterwards.  This gate
    only requires that they are stated -- it deliberately does not judge the
    load value: a busy host is not by itself an invalid measurement (the
    per-row evidence already carries a noise diagnostic), and refusing on load
    would make the gate unusable on shared machines.
    """
    text = io.open(path, encoding='utf-8', errors='replace').read()
    out = []
    for rx in CONDITIONS_RES:
        m = rx.search(text)
        out.append(m.group(1) if m else None)
    return out[0], out[1]


SOURCE_ROOT_RE = re.compile(r'^- source root: `([^`]+)`\s*$', re.M)


def parse_source_root(path):
    """The source root the report's relative paths are resolved against."""
    text = io.open(path, encoding='utf-8', errors='replace').read()
    m = SOURCE_ROOT_RE.search(text)
    return m.group(1) if m else None







































































































































def main(argv):
    if len(argv) != 2:
        sys.stderr.write('usage: %s REPORT.md\n' % argv[0])
        return 2
    # SP181: a MISSING report is not a failure.  The report is produced by
    # scripts/perf-floor-gate.sh, which runs the benchmarks and is deliberately
    # kept out of the default test run (it is host- and load-sensitive).  A
    # clean checkout therefore has no report, and this check must say so rather
    # than fail: the CMake comment at tests/CMakeLists.txt:250-255 already
    # promised a SKIP, but the script returned 2 and CTest saw a red test that
    # no developer could clear without running a benchmark gate.
    #
    # Distinguish the two cases:
    #   missing  -> SKIP (rc 77, the CTest skip convention) with a reason
    #   unreadable / malformed -> still a failure, that is a real defect
    try:
        rows = parse_measurements(argv[1])
        sources = parse_floor_sources(argv[1])
    except FileNotFoundError:
        print('RESULT: SKIP -- %s does not exist' % argv[1])
        print('Run scripts/perf-floor-gate.sh --build-dir <dir> to generate it.')
        return 77
    except OSError as exc:
        sys.stderr.write('cannot read %s: %s\n' % (argv[1], exc))
        return 2
    if not rows:
        sys.stderr.write('no performance rows found in %s\n' % argv[1])
        return 2

    # SP182: refuse to assert on a STALE report.  The report carries the
    # fingerprint of the kernel sources it measured; recompute it here.  A
    # mismatch means the tree has changed since the benchmark ran, so every
    # number in the report describes code that is no longer here -- asserting on
    # them would be a pass or a fail about the wrong source.
    #
    # Three cases, same discipline as the missing-report case (D-422):
    #   fingerprint absent  -> SKIP: the report predates SP182 and cannot be
    #                          validated.  Regenerating is the fix.
    #   fingerprint differs -> FAIL: the report is definitely stale.
    #   fingerprint matches -> proceed.
    recorded = parse_fingerprint(argv[1])
    # SP185: the report carries the root its relative paths belong to.  Use it
    # instead of guessing from the current working directory -- the guess made
    # the verdict depend on where the caller stood, and reported "the kernels
    # changed" when in fact nothing but the cwd had changed.
    root = parse_source_root(argv[1])
    if root is None or not os.path.isdir(os.path.join(root, 'src')):
        root = os.path.dirname(os.path.dirname(os.path.abspath(argv[1])))
        if not os.path.isdir(os.path.join(root, 'src')):
            root = os.getcwd()
    if recorded is None:
        print('RESULT: SKIP -- the report has no kernel fingerprint')
        print('Regenerate it with scripts/perf-floor-gate.sh to enable the')
        print('staleness check (reports written before SP182 lack the line).')
        return 77
    recorded_ver, recorded_hex = recorded
    if recorded_ver != FINGERPRINT_VERSION:
        # An older algorithm cannot be validated by this consumer: we do not
        # know what it covered, so we cannot say whether the code changed.
        # Guessing "stale" would be a false accusation; passing would be a
        # false assurance.  Regenerating is the only honest remedy.
        print('RESULT: SKIP -- report uses kernel fingerprint v%d, this gate '
              'validates v%d' % (recorded_ver, FINGERPRINT_VERSION))
        print('Regenerate with scripts/perf-floor-gate.sh.')
        return 77
    cpu_model, load_seen = parse_conditions(argv[1])
    if cpu_model is None or load_seen is None:
        print('RESULT: SKIP -- the report does not state the conditions it '
              'measured under (cpu / load)')
        print('Regenerate it with scripts/perf-floor-gate.sh (reports written '
              'before SP186 lack the lines).')
        return 77
    recorded_bins = parse_binaries(argv[1])
    if not recorded_bins:
        print('RESULT: SKIP -- the report does not identify the binaries it '
              'measured')
        print('Regenerate it with scripts/perf-floor-gate.sh (reports written '
              'before SP184 lack the line).')
        return 77
    bin_problems = check_binaries(recorded_bins, root)
    if bin_problems:
        sys.stderr.write('RESULT: FAIL -- the numbers came from a different '
                         'producer\n')
        for problem in bin_problems:
            sys.stderr.write('  %s\n' % problem)
        sys.stderr.write('The reported measurements were produced by executables '
                         'that are gone or have changed (rebuild, different '
                         'optimization flags, or edited benchmark harness).\n')
        sys.stderr.write('Re-run scripts/perf-floor-gate.sh to regenerate '
                         'them.\n')
        return 1

    try:
        actual = kernel_fingerprint(root)
    except FingerprintScopeError as exc:
        # Cannot decide whether the report is stale, and the cause is a repo
        # problem that must be fixed rather than skipped (SP181's rule: only a
        # MISSING report is a skip; anything unclassifiable fails loudly).
        sys.stderr.write('RESULT: FAIL -- cannot fingerprint the source tree\n')
        sys.stderr.write('  %s\n' % exc)
        return 2
    if actual != recorded_hex:
        sys.stderr.write('RESULT: FAIL -- the report is stale\n')
        sys.stderr.write('  recorded kernel fingerprint: %s\n' % recorded_hex)
        sys.stderr.write('  current  kernel fingerprint: %s\n' % actual)
        sys.stderr.write('The kernels changed after this report was generated, so\n')
        sys.stderr.write('its measurements describe code that no longer exists.\n')
        sys.stderr.write('Re-run scripts/perf-floor-gate.sh to regenerate it.\n')
        return 1

    unsourced = []
    design = []

    print('%-12s %-10s %-9s %-8s %-12s %s'
          % ('primitive', 'measured', 'floor', 'ratio', 'class', 'lost range'))
    print('-' * 78)
    for prim, cpb, floor, status in rows:
        if cpb <= 0 or floor <= 0:
            print('%-12s %-10s %-9s %-8s %-12s %s'
                  % (prim, 'n/a', floor, '-', 'skipped', '-'))
            continue
        over = floor / cpb - 1.0
        klass = 'observed'
        lost = '-'
        if over > 0.005:
            text = sources.get(prim, '')
            if is_design_point(text):
                klass = 'design'
                lost = '%.2f%%' % (100 * over)
                design.append((prim, cpb, floor, over))
            else:
                klass = 'UNSOURCED'
                lost = '%.2f%%' % (100 * over)
                unsourced.append((prim, cpb, floor, over))
        print('%-12s %-10.6f %-9.4f %-8.4f %-12s %s'
              % (prim, cpb, floor, cpb / floor, klass, lost))

    if design:
        print()
        print('Design-point floors (declared, with the detection range they cost):')
        for prim, cpb, floor, over in design:
            print('  %-12s floor %.4f is %.2f%% above the measured %.6f;'
                  % (prim, floor, 100 * over, cpb))
            print('  %-12s regressions up to %.2f%% will be reported as PASS.'
                  % ('', 100 * over))

    if unsourced:
        print()
        print('RESULT: FAIL -- %d floor(s) sit above the measurement with no'
              % len(unsourced))
        print('design-point justification:')
        for prim, cpb, floor, over in unsourced:
            print('  %-12s floor %.4f > measured %.6f (+%.2f%%), unexplained'
                  % (prim, floor, cpb, 100 * over))
        return 1

    print()
    # SP186: print the conditions alongside the verdict so a reader (or a later
    # investigation) can tell whether the numbers are comparable to a different
    # run without opening the report.
    print('measured under: cpu=%s' % cpu_model)
    print('                load=%s' % load_seen)
    print('RESULT: PASS -- every floor is either below the measurement or a')
    print('declared design point with its lost range stated')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
