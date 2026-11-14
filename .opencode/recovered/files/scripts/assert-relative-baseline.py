


































import sys

TOLERANCE = 0.08


def parse_report(path):
    text = io.open(path, encoding='utf-8').read()
    cpu = re.search(r'^- cpu: `([^`]*)`', text, re.M)
    fp = re.search(r'^- kernel fingerprint: `([^`]*)`', text, re.M)
    if not cpu or not fp:
        return None
    values = {}
    for line in text.split('\n'):
        if not line.startswith('| `'):
            continue
        cols = [c.strip() for c in line.strip().strip('|').split('|')]
        if len(cols) < 6:
            continue
        prim = cols[0].strip('`')
        try:
            values[prim] = float(cols[2])
        except ValueError:
            continue
    return {'cpu': cpu.group(1), 'fingerprint': fp.group(1), 'values': values}


def parse_baseline(path):
    cpu = None
    fp = None
    values = {}
    for line in io.open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if line.startswith('# cpu: '):
            cpu = line[len('# cpu: '):]
        elif line.startswith('# kernel fingerprint: '):
            fp = line[len('# kernel fingerprint: '):]
        elif line and not line.startswith('#'):
            parts = line.split('\t')
            if len(parts) >= 2:
                try:
                    values[parts[0]] = float(parts[1])
                except ValueError:
                    pass
    return {'cpu': cpu, 'fingerprint': fp, 'values': values}


def main(argv):
    if len(argv) != 3:
        print('usage: assert-relative-baseline.py REPORT BASELINE')
        return 2
    report_path, baseline_path = argv[1], argv[2]
    if not os.path.isfile(report_path):
        print('RESULT: SKIP -- no report at %s' % report_path)
        return 77
    if not os.path.isfile(baseline_path):
        print('RESULT: SKIP -- no baseline at %s' % baseline_path)
        return 77
    report = parse_report(report_path)
    if report is None:
        print('RESULT: FAIL -- report has no cpu/fingerprint header')
        return 1
    baseline = parse_baseline(baseline_path)
    if baseline['cpu'] is None or baseline['fingerprint'] is None:
        print('RESULT: FAIL -- baseline has no cpu/fingerprint header')
        return 1
    if report['cpu'] != baseline['cpu']:
        print('RESULT: SKIP -- different CPU: report %r, baseline %r'
              % (report['cpu'], baseline['cpu']))
        return 77
    if report['fingerprint'] != baseline['fingerprint']:
        print('RESULT: SKIP -- kernel fingerprint changed: report %r, baseline %r'
              % (report['fingerprint'], baseline['fingerprint']))
        return 77

    print('%-12s %10s %10s %8s  %s' % ('primitive', 'baseline', 'current', 'delta', 'verdict'))
    print('-' * 62)
    regressions = []
    compared = 0
    for prim in sorted(report['values']):
        cur = report['values'][prim]
        if prim not in baseline['values']:
            print('%-12s %10s %10.6f %8s  no baseline (new primitive)'
                  % (prim, '-', cur, '-'))
            continue
        base = baseline['values'][prim]
        delta = (cur / base - 1.0) * 100.0 if base else 0.0
        if cur > base * (1.0 + TOLERANCE):
            verdict = 'REGRESSION > %.0f%%' % (TOLERANCE * 100.0)
            regressions.append((prim, base, cur, delta))
        else:
            verdict = 'ok'
        compared += 1
        print('%-12s %10.6f %10.6f %+7.2f%%  %s' % (prim, base, cur, delta, verdict))

    if compared == 0:
        print('RESULT: SKIP -- no primitive is present in both report and baseline')
        return 77
    if regressions:
        for prim, base, cur, delta in regressions:
            print('  %s: %.6f -> %.6f (%+.2f%%), tolerance %.0f%%'
                  % (prim, base, cur, delta, TOLERANCE * 100.0))
        print('RESULT: FAIL -- %d primitive(s) regressed against the accepted baseline'
              % len(regressions))
        return 1
    print('RESULT: PASS -- %d primitive(s) within %.0f%% of the accepted baseline'
          % (compared, TOLERANCE * 100.0))
    return 0


if __name__ == '__main__':
