import io
p = 'scripts/build-all.sh'
s = io.open(p, encoding='utf-8', newline='').read()
old = """    local rc=$?
    FAILED_STAGES+=("${name} (rc=${rc})")"""
new = """    # NB: `local rc=$?` captures the status of the `local` builtin, which is 0,
    # so a failing stage was reported as (rc=0).  Capture the status first.
    rc=$?
    FAILED_STAGES+=("${name} (rc=${rc})")"""
if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('run_stage rc-capture bug fixed')
else:
    print('PATTERN NOT FOUND')

