#!/usr/bin/env bash
# oracle-diff.sh -- differential test a candidate implementation against the
# OpenSSL oracle.
#
# The oracle generates a deterministic request stream (--repeat/--seed, the
# oracle's own options, see ossl_oracle --help), both sides answer it, and the
# answers are compared line by line. The first
# mismatch prints the complete request (algorithm, key, iv, aad, pt) and both
# outputs.
#
# The candidate CLI must speak the same line protocol as tests/oracle/
# ossl_oracle (see tests/oracle/PROTOCOL.md): read one request per line on
# stdin, write one response line per request on stdout.
#
# Usage:
#   scripts/oracle-diff.sh --candidate ./build/my_cli
#   scripts/oracle-diff.sh --algo aes-128-gcm --count 2000 --seed 1 \
#                          --candidate ./build/my_cli --stop-on-first
#   scripts/oracle-diff.sh --count 500 --candidate ./build/my_cli
#
# --jobs is not implemented (the comparison is sequential); it is deliberately
# not advertised here, and passing it exits 2 as an unknown argument.
#
# Exit: 0 = all compared lines match, 1 = mismatch or failure, 2 = usage.
set -u

CANDIDATE=""
ALGO=""
COUNT=1000
SEED=12345
STOP_FIRST=0
VERBOSE=0

while [ $# -gt 0 ]; do
    case "$1" in
        --candidate) CANDIDATE="$2"; shift 2 ;;
        --algo)      ALGO="$2";      shift 2 ;;
        --count)     COUNT="$2";     shift 2 ;;
        --seed)      SEED="$2";      shift 2 ;;
        --stop-on-first) STOP_FIRST=1; shift ;;
        --verbose)   VERBOSE=1; shift ;;
        -h|--help)
            sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'
            exit 0 ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

if [ -z "$CANDIDATE" ]; then
    echo "error: --candidate is required" >&2
    exit 2
fi
if [ ! -x "$CANDIDATE" ]; then
    echo "error: candidate '$CANDIDATE' is not executable" >&2
    exit 2
fi

ROOT=$(cd "$(dirname "$0")/.." && pwd)
ORACLE_DIR="$ROOT/tests/oracle"
ORACLE="$ORACLE_DIR/ossl_oracle"

if [ ! -x "$ORACLE" ]; then
    echo "building $ORACLE ..."
    ( cd "$ORACLE_DIR" && \
      gcc -std=c99 -O2 -Wall -Wextra -Werror -o ossl_oracle ossl_oracle.c -lcrypto ) \
      || { echo "BUILD FAILED" >&2; exit 1; }
fi

if [ -n "$ALGO" ]; then
    if ! "$ORACLE" --list | grep -qx "$ALGO"; then
        echo "error: unknown algorithm '$ALGO'" >&2
        echo "known:" >&2
        "$ORACLE" --list | tr '\n' ' ' >&2
        echo >&2
        exit 2
    fi
    ALGOS="$ALGO"
else
    ALGOS=$("$ORACLE" --list)
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

pass=0
fail=0
skip=0
first_shown=0
total=0

for algo in $ALGOS; do
    "$ORACLE" --repeat "$COUNT" --seed "$SEED" --algo "$algo" --emit-requests \
        > "$tmp/$algo.oracle" 2>"$tmp/$algo.oracle.err"
    if [ $? -ne 0 ]; then
        echo "FAIL $algo: oracle failed" >&2
        cat "$tmp/$algo.oracle.err" >&2
        exit 1
    fi

    # strip the "REQ " prefix; the candidate sees the bare protocol lines.
    # Filter first, then strip: applying sed to the whole file would also
    # rewrite the response lines and double the stream length.
    grep '^REQ ' "$tmp/$algo.oracle" | sed 's/^REQ //' > "$tmp/$algo.requests"
    grep -v '^REQ ' "$tmp/$algo.oracle" > "$tmp/$algo.want"

    "$CANDIDATE" < "$tmp/$algo.requests" > "$tmp/$algo.got" 2>"$tmp/$algo.cand.err"
    cand_rc=$?
    if [ $cand_rc -ne 0 ]; then
        echo "FAIL $algo: candidate exited $cand_rc" >&2
        head -5 "$tmp/$algo.cand.err" >&2
        exit 1
    fi

    n_want=$(wc -l < "$tmp/$algo.want")
    n_got=$(wc -l < "$tmp/$algo.got")
    if [ "$n_want" -ne "$n_got" ]; then
        echo "FAIL $algo: oracle produced $n_want lines, candidate $n_got" >&2
        exit 1
    fi

    # Walk both files together so a mismatch can print the request.
    paste -d'\t' "$tmp/$algo.requests" "$tmp/$algo.want" "$tmp/$algo.got" \
    | awk -F'\t' -v algo="$algo" -v stop="$STOP_FIRST" -v verbose="$VERBOSE" '
        {
            req = $1; want = $2; got = $3;
            total++;
            if (want == got) { pass++; next }
            # both sides refusing to support a primitive is a match in spirit
            if (want ~ /^ERR unsupported/ && got ~ /^ERR unsupported/) {
                skip++; pass++; next
            }
            fail++;
            if (stop || fail <= 5) {
                printf "MISMATCH [%s]\n", algo;
                printf "  request : %s\n", req;
                printf "  oracle  : %s\n", want;
                printf "  candidate: %s\n", got;
            }
            if (stop) exit 3;
        }
        END {
            printf "RESULT\t%d\t%d\t%d\t%d\n", pass, fail, skip, total;
        }' > "$tmp/$algo.diff"
    rc=$?
    cat "$tmp/$algo.diff" | grep -v '^RESULT'
    if [ $rc -eq 3 ]; then
        echo "stopping at first mismatch (--stop-on-first)"
        exit 1
    fi

    line=$(grep '^RESULT' "$tmp/$algo.diff")
    p=$(echo "$line" | cut -f2)
    f=$(echo "$line" | cut -f3)
    s=$(echo "$line" | cut -f4)
    t=$(echo "$line" | cut -f5)
    pass=$((pass + p))
    fail=$((fail + f))
    skip=$((skip + s))
    total=$((total + t))

    if [ "$VERBOSE" -eq 1 ] || [ "$f" -ne 0 ]; then
        printf '%-22s pass=%-6d fail=%-4d unsupported=%-4d total=%d\n' \
            "$algo" "$p" "$f" "$s" "$t"
    fi
done

echo "---"
if [ "$total" -gt 0 ]; then
    pct=$((pass * 10000 / total))
    printf 'pass=%d fail=%d unsupported=%d total=%d  pass-rate=%d.%02d%%\n' \
        "$pass" "$fail" "$skip" "$total" $((pct / 100)) $((pct % 100))
else
    echo "no cases were compared"
fi

if [ "$fail" -ne 0 ]; then
    echo "DIFF FAILED"
    exit 1
fi
echo "DIFF OK"
exit 0
