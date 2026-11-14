import io

# `local rc=$?` evaluates $? AFTER the `local` builtin has already run, so rc is
# always 0 and every handshake-failure branch below is unreachable.  Capture the
# status first, then declare.  Applies to every site where the previous line is
# the command whose status we want.
files = ['scripts/tls12-interop.sh', 'scripts/tls13-interop.sh', 'scripts/tls12-resume-interop.sh']
total = 0
for f in files:
    s = io.open(f, encoding='utf-8', newline='').read()
    before = s.count('local rc=$?') + s.count('local rc=${PIPESTATUS[1]}')
    s = s.replace('local rc=$?', 'rc=$?')
    s = s.replace('local rc=${PIPESTATUS[1]}', 'rc=${PIPESTATUS[1]}')
    after = s.count('rc=$?') + s.count('rc=${PIPESTATUS[1]}')
    io.open(f, 'w', encoding='utf-8', newline='').write(s)
    total += before
    print('%s: %d site(s) fixed' % (f, before))
print('total fixed: %d' % total)

