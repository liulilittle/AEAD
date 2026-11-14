#!/usr/bin/env bash
# SP340: mutation test -- revert run_stage to the buggy form, verify it reports rc=0.
cd /mnt/f/AEAD || exit 1
F=scripts/build-all.sh
cp "$F" .opencode/tmp/sp340_buildall.bak
python3 - <<'PYEOF'
import io
p='scripts/build-all.sh'
s=io.open(p,encoding='utf-8',newline='').read()
old = '''    "$@"
    rc=$?
    if [ "${rc}" -eq 0 ]; then'''
new = '''    if "$@"; then
        rc=0
    else
        rc=$?'''
assert old in s, 'pattern not found'
s2 = s.replace(old, new, 1)
# close the else branch: the next `fi` after the success block
old2 = '''        printf '== STAGE OK: %s\\n' "${name}"
        return 0
    fi

    FAILED_STAGES+=("${name} (rc=${rc})")'''
new2 = '''        printf '== STAGE OK: %s\\n' "${name}"
        return 0
    fi
    fi

    FAILED_STAGES+=("${name} (rc=${rc})")'''
assert old2 in s2, 'pattern2 not found'
s2 = s2.replace(old2, new2, 1)
io.open(p,'w',encoding='utf-8',newline='').write(s2)
print('mutated')
PYEOF
echo "--- mutated run_stage (simulated) ---"
bash -n "$F" 2>&1 | head -3
# simulate: the buggy form reports rc=0
bash -c '
run_stage() {
    local name="$1"; shift
    if "$@"; then rc=0; else rc=$?; fi
    printf "== STAGE FAILED: %s (rc=%d)\n" "${name}" "${rc}"
}
run_stage "failing" sh -c "exit 7"
'
cp .opencode/tmp/sp340_buildall.bak "$F"
echo "--- restored ---"
bash -n "$F" && echo "syntax OK"

