set -u
cd /mnt/f/AEAD || exit 1
SNIP=docs/snippets/snippet_backends.c
echo "== (1) without the sanitizer flags (the pre-fix behaviour)"
set +e
gcc -std=c99 -Wall -Werror -Iinclude "$SNIP" build-c0-san/libaead.a \
    -o .opencode/tmp/snips-noerr 2>.opencode/tmp/sp220-nofix.err
echo "rc=$?"
set -e
grep -m2 -E 'undefined reference|__asan|__ubsan' .opencode/tmp/sp220-nofix.err | sed 's/^/   /'

echo "== (2) with the flags the build itself records"
FLAGS=$(grep -m1 -E '^  FLAGS = .*-fsanitize=' build-c0-san/build.ninja \
        | sed 's/^  FLAGS = //' | tr ' ' '\n' \
        | grep -E '^-fsanitize=-[a-z,]*|^-fno-sanitize-recover=' | tr '\n' ' ')
echo "   flags: $FLAGS"
set +e
gcc -std=c99 -Wall -Werror -Iinclude $FLAGS "$SNIP" build-c0-san/libaead.a \
    -o .opencode/tmp/snips-err 2>.opencode/tmp/sp220-fix.err
echo "rc=$?"
set -e
tail -2 .opencode/tmp/sp220-fix.err
echo "== (3) run the sanitized snippet"
set +e
.opencode/tmp/snips-err > .opencode/tmp/sp220-run.out 2>&1
echo "rc=$?"
set -e
tail -2 .opencode/tmp/sp220-run.out

