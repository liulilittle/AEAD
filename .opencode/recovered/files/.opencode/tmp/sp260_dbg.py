import io, os, re
ROOT = '/mnt/f/AEAD'
name = 'AEAD_AES_BCAST_BYTES'
hdr = 'aead_common.h'
for base in ['src', 'tests', 'bench', 'docs', 'scripts']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git', 'backups')]
        for fn in filenames:
            if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                continue
            p = os.path.join(dirpath, fn)
            try:
                t = io.open(p, encoding='utf-8', errors='replace').read()
            except Exception:
                continue
            if os.path.basename(p) == hdr:
                continue
            if re.search(r'\b%s\b' % re.escape(name), t):
                print('USED in %s' % os.path.relpath(p, ROOT))

