#!/usr/bin/env python3
import io, os, subprocess
ROOT = '/mnt/f/AEAD'
probe = os.path.join(ROOT, '.opencode/tmp/sp335_cam.c')
io.open(probe, 'w', encoding='utf-8', newline='\n').write(
    '#include <stdio.h>\n#include "vectors/kat_camellia.h"\n'
    'int main(void){printf("%d\\n",(int)KAT_CAMELLIA_COUNT);return 0;}\n')
r = subprocess.run(['gcc', '-I' + ROOT + '/tests', probe, '-o', ROOT + '/.opencode/tmp/sp335_cam'],
                   capture_output=True, text=True, timeout=60)
if r.returncode != 0:
    print('compile failed: %s' % r.stderr[:300]); raise SystemExit(1)
r2 = subprocess.run([ROOT + '/.opencode/tmp/sp335_cam'], capture_output=True, text=True, timeout=30)
print('KAT_CAMELLIA_COUNT = %s' % r2.stdout.strip())

