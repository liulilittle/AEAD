import io

p = 'scripts/verify-isa-flags.sh'
s = io.open(p, encoding='utf-8', newline='').read()

start = s.index("found = {}     # (target, src) -> option list")
end = s.index("PY\n}\n", start) + len("PY\n}\n")

new = '''found = {}     # (target, src) -> option list
for line in out.splitlines():
    m = re.search(r' -c (\\S+\\.c)$', line)
    if not m or pattern not in m.group(1):
        continue
    if 'aead_shared.dir' in line:
        target = 'shared'
    elif 'aead.dir' in line:
        target = 'static'
    else:
        continue
    found[(target, m.group(1))] = options(line)

# One baseline per target: the two libraries have different plumbing (-fPIC,
# -fvisibility=hidden), so each is diffed against its own plain_baseline.c and
# the resulting per-file option lists must be identical.
#
# The parity check below is deliberately on the ABSOLUTE lists, not on the
# diffs: an option applied to a whole target (e.g. a copy-paste
# target_compile_options(aead ...) instead of the directory-scoped
# set_source_files_properties) also lands on the baseline and therefore cancels
# out of the diff.  Absolute comparison sees it.
extras = {}
absolute = {}
targets = sorted({t for (t, _s) in found})
for target in targets:
    base = [v for (t, k), v in found.items()
            if t == target and k.endswith('plain_baseline.c')]
    if len(base) != 1:
        print('ERROR: exactly one plain_baseline.c command expected for target '
              '%s, got %d' % (target, len(base)), file=sys.stderr)
        sys.exit(1)
    bset = set(base[0])
    for (t, src) in found:
        if t != target or src.endswith('plain_baseline.c'):
            continue
        extra = [x for x in found[(t, src)] if x not in bset]
        extras.setdefault(src, {})[target] = ' '.join(extra) if extra else '(none)'
        absolute.setdefault(src, {})[target] = ' '.join(found[(t, src)])

# -fPIC / -fvisibility=hidden are shared-vs-static plumbing, not per-file
# options; they are the only tokens allowed to differ.
PLUMBING = ('-fPIC', '-fvisibility=hidden', '-D', '-I')
def strip_plumbing(tokens):
    return [t for t in tokens if not t.startswith(PLUMBING)]

for src in sorted(extras):
    per = extras[src]
    st = absolute.get(src, {}).get('static', '-')
    sh = absolute.get(src, {}).get('shared', '-')
    if st != '-' and sh != '-':
        st = ' '.join(strip_plumbing(st.split()))
        sh = ' '.join(strip_plumbing(sh.split()))
    print('%s\\t%s\\t%s\\t%s\\t%s' % (src, per.get('static', '-'),
                                     per.get('shared', '-'), st, sh))
PY
}
'''

s = s[:start] + new + s[end:]

# The loops now receive five columns; the static/shared per-file columns are
# compared by check_parity, the absolute columns by check_absolute_parity.
s = s.replace(
    "while IFS=$'\\t' read -r src static_flags shared_flags; do",
    "while IFS=$'\\t' read -r src static_flags shared_flags static_abs shared_abs; do", 1)
s = s.replace(
    "    check_parity \"${base}\" \"${static_flags}\" \"${shared_flags}\"\n",
    "    check_parity \"${base}\" \"${static_flags}\" \"${shared_flags}\"\n"
    "    check_parity \"${base} (absolute)\" \"${static_abs}\" \"${shared_abs}\"\n", 1)
s = s.replace(
    "while IFS=$'\\t' read -r src flags shared_flags; do\n    [ -n \"${src}\" ] || continue\n    base=\"$(basename \"${src}\")\"\n    [ \"${VERBOSE}\" -eq 1 ] && printf '  flags %-20s %s\\n' \"${base}\" \"${flags}\"\n    check_parity \"${base}\" \"${flags}\" \"${shared_flags}\"\n",
    "while IFS=$'\\t' read -r src flags shared_flags _static_abs shared_abs; do\n    [ -n \"${src}\" ] || continue\n    base=\"$(basename \"${src}\")\"\n    [ \"${VERBOSE}\" -eq 1 ] && printf '  flags %-20s %s\\n' \"${base}\" \"${flags}\"\n    check_parity \"${base}\" \"${flags}\" \"${shared_flags}\"\n", 1)
s = s.replace(
    "    while IFS=$'\\t' read -r src flags shared_flags; do\n        [ -n \"${src}\" ] || continue\n        base=\"$(basename \"${src}\")\"",
    "    while IFS=$'\\t' read -r src flags shared_flags _static_abs shared_abs; do\n        [ -n \"${src}\" ] || continue\n        base=\"$(basename \"${src}\")\"", 1)

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('patched: absolute parity + five-column loops')

