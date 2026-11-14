import io, os, glob
ROOT = '/mnt/f/AEAD'
logs = sorted(glob.glob(os.path.join(ROOT, 'build', '*matrix*.log'))
              + glob.glob(os.path.join(ROOT, 'build', 'qemu*.log')))
print('matrix-ish logs: %d' % len(logs))
for p in logs[-6:]:
    try:
        s = io.open(p, encoding='utf-8', errors='replace').read()
    except Exception:
        continue
    n_sigill = s.count('pq_simd') and s.count('SIGILL(unexpected)')
    print('%-46s pq_simd=%d unexpected=%d mtime=%s' % (
        os.path.basename(p), s.count('pq_simd'),
        s.count('SIGILL(unexpected)'),
        __import__('time').strftime('%m-%d %H:%M', __import__('time').localtime(os.path.getmtime(p)))))

