import io, os
ROOT = '/mnt/f/AEAD'
src = io.open(os.path.join(ROOT, 'tests/digest/bench_digest.c'), encoding='utf-8').read()
i = src.find('if (argc > 1)')
print(src[i:i+700])

