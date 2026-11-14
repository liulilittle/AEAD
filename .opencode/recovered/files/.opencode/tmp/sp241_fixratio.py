import io

p = '.opencode/tmp/bench_ratio.sh'
s = io.open(p, encoding='utf-8', newline='').read()
old = 'gcc -std=c99 -O3 -Iinclude "$OUT/p.c" .opencode/tmp/b-full/libaead.a -lcrypto -o "$OUT/p" 2>&1 | head -20'
new = ('# The library path must be a real build tree: `build/wsl-release-native` is\n'
       '# produced by `scripts/build-wsl.sh release native`, which the doc tells the\n'
       '# reader to run first.  The previous `.opencode/tmp/b-full/libaead.a` was never\n'
       '# created by any script, so the documented reproduce command died at link time.\n'
       'LIB="${AEAD_RATIO_LIB:-$PWD/build/wsl-release-native/libaead.a}"\n'
       '[ -f "$LIB" ] || { echo "MISSING LIBRARY: $LIB (run scripts/build-wsl.sh release native)"; exit 1; }\n'
       'gcc -std=c99 -O3 -Iinclude "$OUT/p.c" "$LIB" -lcrypto -o "$OUT/p" 2>&1 | head -20')
if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('bench_ratio.sh link line fixed')
else:
    print('PATTERN NOT FOUND')

