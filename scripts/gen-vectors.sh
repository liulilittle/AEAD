#!/usr/bin/env bash
# gen-vectors.sh -- generate the differential baseline corpus.
#
# For every algorithm known to tests/oracle/ossl_oracle, emit N deterministic
# random requests and their oracle answers into tests/vectors/generated/.
# The output is idempotent: the same --count/--seed always produce
# byte-identical files (the oracle uses an xorshift64* PRNG seeded from
# --seed).
#
# Usage:
#   scripts/gen-vectors.sh                     # 2000 cases per algorithm
#   scripts/gen-vectors.sh --count 500
#   scripts/gen-vectors.sh --seed 42 --count 2000
#   scripts/gen-vectors.sh --algo aes-128-gcm  # single algorithm
#   scripts/gen-vectors.sh --check             # verify idempotence, write nothing
#
# Requires: gcc, libcrypto (OpenSSL 3.0), bash.
set -u

COUNT=2000
SEED=12345
ONLY=""
CHECK=0

while [ $# -gt 0 ]; do
    case "$1" in
        --count) COUNT="$2"; shift 2 ;;
        --seed)  SEED="$2";  shift 2 ;;
        --algo)  ONLY="$2";  shift 2 ;;
        --check) CHECK=1;    shift ;;
        -h|--help)
            sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'
            exit 0 ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

ROOT=$(cd "$(dirname "$0")/.." && pwd)
ORACLE_DIR="$ROOT/tests/oracle"
OUT_DIR="$ROOT/tests/vectors/generated"
ORACLE="$ORACLE_DIR/ossl_oracle"

if [ ! -x "$ORACLE" ]; then
    echo "building $ORACLE ..."
    ( cd "$ORACLE_DIR" && \
      gcc -std=c99 -O2 -Wall -Wextra -Werror -o ossl_oracle ossl_oracle.c -lcrypto ) \
      || { echo "BUILD FAILED" >&2; exit 1; }
fi

mkdir -p "$OUT_DIR"

if [ -n "$ONLY" ]; then
    ALGOS="$ONLY"
else
    ALGOS=$("$ORACLE" --list)
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

total=0
for algo in $ALGOS; do
    out="$OUT_DIR/$algo.txt"
    "$ORACLE" --repeat "$COUNT" --seed "$SEED" --algo "$algo" --emit-requests \
        > "$tmp/$algo.new" 2> "$tmp/$algo.err"
    rc=$?
    if [ $rc -ne 0 ]; then
        echo "FAIL $algo: oracle exited $rc" >&2
        cat "$tmp/$algo.err" >&2
        exit 1
    fi
    if grep -q '^ERR selfcheck' "$tmp/$algo.new"; then
        echo "FAIL $algo: oracle self-check failed" >&2
        grep '^ERR selfcheck' "$tmp/$algo.new" | head -3 >&2
        exit 1
    fi
    n=$(grep -c '^REQ ' "$tmp/$algo.new" || true)
    err=$(grep -c '^ERR ' "$tmp/$algo.new" || true)
    total=$((total + n))

    if [ "$CHECK" -eq 1 ]; then
        if [ -f "$out" ]; then
            if cmp -s "$out" "$tmp/$algo.new"; then
                printf 'idempotent %-22s %5d cases\n' "$algo" "$n"
            else
                printf 'CHANGED    %-22s (existing file differs)\n' "$algo"
                exit 1
            fi
        else
            printf 'missing    %-22s (would create %d cases)\n' "$algo" "$n"
            exit 1
        fi
    else
        mv "$tmp/$algo.new" "$out"
        printf '%-22s %5d cases (%d ERR, all unsupported/badreq expected)\n' \
            "$algo" "$n" "$err"
    fi
done

echo "---"
echo "algorithms: $(printf '%s\n' $ALGOS | wc -l), cases: $total, seed: $SEED"
if [ "$CHECK" -eq 1 ]; then
    echo "idempotence check PASSED"
fi
