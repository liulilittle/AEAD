#!/usr/bin/env bash
# SP272: selftest for check-header-self-containment.sh.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/selfcontain-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead"

mk_good() {
  cat > "$FIX/include/aead/good.h" <<'EOF'
#ifndef AEAD_GOOD_H
#define AEAD_GOOD_H
typedef struct aead_good { int x; } aead_good;
#endif
EOF
}

mk_noguard() {
  cat > "$FIX/include/aead/noguard.h" <<'EOF'
typedef struct aead_noguard { int x; } aead_noguard;
EOF
}

mk_cpponly() {
  cat > "$FIX/include/aead/cpponly.h" <<'EOF'
#ifndef AEAD_CPPONLY_H
#define AEAD_CPPONLY_H
/* Valid C, invalid C++: implicit void* -> int* conversion. */
static inline int *aead_cpponly_cast(void *p) { return p; }
#endif
EOF
}

mk_uses_other() {
  cat > "$FIX/include/aead/uses_other.h" <<'EOF'
#ifndef AEAD_USES_OTHER_H
#define AEAD_USES_OTHER_H
extern int aead_uses_sizeof(struct aead_good g);
#endif
EOF
}
typedef struct aead_noguard { int x; } aead_noguard;
EOF
run_gate "$FIX" | grep -E 'FAIL|RESULT' | head -4

echo
echo "=== fixture: + uses_other.h -> FAIL ==="
rm -f "$FIX"/include/aead/noguard.h
/* Uses a COMPLETE type from good.h WITHOUT including it: sizeof needs the
 * full definition, so compiling this header alone fails. */
cat > "$FIX/include/aead/uses_other.h" <<'EOF'
#ifndef AEAD_USES_OTHER_H
#define AEAD_USES_OTHER_H
extern int aead_uses_sizeof(struct aead_good g);
#endif
EOF
run_gate "$FIX" | grep -E 'FAIL|RESULT' | head -4
    return 1
  fi
  if [ "$want" = "FAIL" ] && [ "$got_rc" -ne 0 ]; then
    echo "  FAIL: expected FAIL for $label"
    echo "$out" | tail -3
    return 1
  fi
  echo "  ok: $label -> $want"
  return 0
}

rc=0

echo "=== real tree ==="
out=$(run_gate "$ROOT")
echo "$out" | tail -1
expect "real tree" PASS "$out" || rc=1

echo
echo "=== fixture: only good.h -> PASS ==="
rm_all
mk_good
out=$(run_gate "$FIX")
expect "good only" PASS "$out" || rc=1

echo
echo "=== fixture: + noguard.h -> FAIL (double include only) ==="
mk_noguard
out=$(run_gate "$FIX")
expect "noguard" FAIL "$out" || rc=1
echo "$out" | grep -q 'FAIL (double include): noguard.h' || { echo "  FAIL: wrong check"; rc=1; }

echo
echo "=== fixture: + cpponly.h -> FAIL (C++ only) ==="
rm_all
mk_good
mk_cpponly
out=$(run_gate "$FIX")
expect "cpponly" FAIL "$out" || rc=1
echo "$out" | grep -q 'FAIL (C++11): cpponly.h' || { echo "  FAIL: wrong check"; rc=1; }

echo
echo "=== fixture: + uses_other.h -> FAIL (C99) ==="
rm_all
mk_good
mk_uses_other
out=$(run_gate "$FIX")
expect "uses_other" FAIL "$out" || rc=1
echo "$out" | grep -q 'FAIL (C99): uses_other.h' || { echo "  FAIL: wrong check"; rc=1; }

echo
if [ "$rc" -eq 0 ]; then
  echo "SELFTEST: PASS"
else
  echo "SELFTEST: FAIL"
fi
exit "$rc"

