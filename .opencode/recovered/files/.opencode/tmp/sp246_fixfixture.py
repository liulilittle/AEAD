import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/check-tree-coverage.sh')
s = io.open(p, encoding='utf-8', newline='').read()

# The fixture writes `add_test(NAME t1 ...)`; ctest parses the literal NAME as
# the test name, so `ctest -N` reports "NAME" and the gate's name-based
# comparison cannot see t1/t2/t3.  Use the unquoted form ctest reads as a name.
old = "                printf 'add_test(NAME t%s COMMAND \"${CMAKE_COMMAND}\" -E echo)\\n' \"$i\""
new = "                printf 'add_test(t%s COMMAND \"${CMAKE_COMMAND}\" -E echo)\\n' \"$i\""
if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('fixture add_test form fixed')
else:
    print('PATTERN NOT FOUND')
    i = s.find('add_test(NAME')
    print(repr(s[i-120:i+160]))

