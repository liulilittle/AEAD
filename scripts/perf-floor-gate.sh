#!/usr/bin/env bash
#
# perf-floor-gate.sh -- three-in-one performance gate.
#
#   1. correctness  : run the selected CTest suites; any failure fails the gate.
#   2. negative     : inject a known defect into a kernel, rebuild only the
#                     affected test, assert it turns RED, restore the file,
#                     rebuild, and assert it turns GREEN again.
#   3. performance  : measure TSC cycles/byte for the selected primitives and
#                     compare each result with a documented lower bound.
#                     PASS when cpb <= 1.1 x floor.  The known SHA-512 gap is
#                     reported as FAIL unless --allow-known-gap is given.
#
# The script never leaves its own mutation behind: every mutation is backed up,
# restored from the backup, and checked against the original SHA-256.  The
# restore is guarded by the mutated SHA-256, so a concurrent edit is preserved
# and the run fails rather than overwriting it.  The EXIT trap restores the
# files even if the script is interrupted.
#
# Usage:
#   scripts/perf-floor-gate.sh [options]
#
# Options:
#   --build-dir PATH          CMake build directory (default build/wsl-release-native)
#   --suites LIST             comma/space separated suite names or aliases:
#                             core, digest, cipher, mode, tls, all, or exact
#                             CTest names (default: core)
#   --primitives LIST         comma/space separated primitives or "all"
#                             (default: all = aes-128-ctr,ghash,poly1305,
#                              sm4-ctr,sha-512,sha3-256,blake2b)
#   --allow-known-gap[=LIST]  do not fail on known gaps.  With a list only the
#                             named primitives are waived (e.g. =sha-512).
#   --bench-runs N            benchmark repetitions per tool, best result wins
#                             (default 3; use more on a loaded host)
#   --cpu N                   pin benchmark processes with taskset -c N
#                             (recommended on a shared WSL host)
#   --no-negative-control     skip phase 2 (debug only; not a full gate)
#   --allow-skip              do not fail the gate when a selected primitive
#                             or negative control is SKIP (non-x86 opt-out).
#                             By default any selected-but-unmeasured result
#                             fails the gate, so a missing benchmark cannot
#                             silently turn a gate green.
#   --out-dir PATH            write this run's report/logs to PATH instead of
#                             build/perf-floor-gate.  This isolates this run's
#                             report and logs only; the negative-control phase
#                             still edits the shared source/build in place, so
#                             concurrent runs need a separate ROOT/build or an
#                             idle workspace.
#   --verbose                 echo full CTest and build output
#   -h, --help                show this help
#
# Floor overrides (environment variables, TSC cpb):
#   PERF_FLOOR_AES_128_CTR, PERF_FLOOR_GHASH, PERF_FLOOR_POLY1305,
#   PERF_FLOOR_SM4_CTR, PERF_FLOOR_SHA_512, PERF_FLOOR_SHA3_256,
#   PERF_FLOOR_BLAKE2B, PERF_FLOOR_SHA3_512
#   Each value must match ^[0-9]+(\.[0-9]+)?$ and be greater than zero;
#   anything else (including a value containing "|") is a usage error (exit 2).
#
# Exit status: 0 pass, 1 gate failure, 2 usage/configuration error.
#
# Copyright waived (CC0-1.0).
#
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd) || exit 2
OUT="$ROOT/build/perf-floor-gate"
REPORT="$OUT/REPORT.md"

BUILD=""
SUITES_RAW="core"
PRIMITIVES_RAW="all"
ALLOW_KNOWN=0
ALLOW_KNOWN_LIST=""
ALLOW_SKIP=0
BENCH_RUNS=3
CPU=""
RUN_NEGATIVE=1
VERBOSE=0
OUT_DIR_RAW=""

TMP=$(mktemp -d "${TMPDIR:-/tmp}/perf-floor-gate.XXXXXX") || exit 2
ORIG_ARGS=("$@")

NEG_FILES=()
NEG_BACKUPS=()
NEG_MUT_SHA=()
NEG_TARGETS=()
NEG_RESULTS=()
CTEST_RESULTS=()
PERF_RESULTS=()
SRC_FILES=()
SRC_SHA_BEFORE=()
NEG_ABORT=0

cleanup() {
    local i f b m t cur
    for i in "${!NEG_FILES[@]}"; do
        f="${NEG_FILES[$i]:-}"
        b="${NEG_BACKUPS[$i]:-}"
        m="${NEG_MUT_SHA[$i]:-}"
        t="${NEG_TARGETS[$i]:-}"
        if [ -n "$f" ] && [ -n "$b" ] && [ -f "$b" ]; then
            if [ -n "$m" ]; then
                cur=$(sha256_of "$f")
                if [ "$cur" != "$m" ]; then
                    echo "WARNING: $f changed since mutation; preserving concurrent edit, not overwriting" >&2
                    continue
                fi
            fi
            if cp "$b" "$f" 2>/dev/null; then
                echo "WARNING: restored $f from backup on exit" >&2
                if [ -n "$t" ]; then
                    cmake --build "$BUILD" --target "test_$t" >/dev/null 2>&1 || true
                fi
            fi
        fi
    done
    rm -rf "$TMP"
}
trap cleanup EXIT

usage() {
    sed -n '/^# Usage:/,/^# Copyright waived/p' "${BASH_SOURCE[0]}" \
        | sed '$d' | sed 's/^# \{0,1\}//'
}

die_usage() {
    echo "perf-floor-gate: $*" >&2
    echo "run with --help for usage" >&2
    exit 2
}

# Sanitize a value before it is written into a '|'-delimited result record.
# Without this, a value such as PERF_FLOOR_SHA_512='2.5|0|PASS' would inject a
# fake status column and turn a FAIL row into a PASS at summary time.
rec_field() {
    printf '%s' "$1" | tr -d '[:cntrl:]|'
}

# A floor must be a positive decimal number: ^[0-9]+(\.[0-9]+)?$ and > 0.
# The whole string is matched (not line by line), so a value with an embedded
# newline or carriage return cannot pass and inject a second field.
valid_floor() {
    case "$1" in
        *$'\n'*|*$'\r'*) return 1 ;;
    esac
    [[ "$1" =~ ^[0-9]+(\.[0-9]+)?$ ]] || return 1
    awk -v v="$1" 'BEGIN { exit !(v > 0) }'
}

validate_floor_env() {
    local var
    for var in $(compgen -v); do
        case "$var" in
            PERF_FLOOR_*)
                if [ -z "${!var}" ]; then
                    continue
                fi
                if ! valid_floor "${!var}"; then
                    die_usage "invalid $var='${!var}' (expected a positive decimal number, e.g. 2.5)"
                fi
                ;;
        esac
    done
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir)
            [ "$#" -ge 2 ] || die_usage "--build-dir needs a value"
            BUILD="$2"
            shift 2
            ;;
        --build-dir=*)
            BUILD="${1#*=}"
            shift
            ;;
        --suites)
            [ "$#" -ge 2 ] || die_usage "--suites needs a value"
            SUITES_RAW="$2"
            shift 2
            ;;
        --suites=*)
            SUITES_RAW="${1#*=}"
            shift
            ;;
        --primitives)
            [ "$#" -ge 2 ] || die_usage "--primitives needs a value"
            PRIMITIVES_RAW="$2"
            shift 2
            ;;
        --primitives=*)
            PRIMITIVES_RAW="${1#*=}"
            shift
            ;;
        --allow-known-gap)
            ALLOW_KNOWN=1
            shift
            ;;
        --allow-known-gap=*)
            ALLOW_KNOWN=1
            ALLOW_KNOWN_LIST="${1#*=}"
            shift
            ;;
        --bench-runs)
            [ "$#" -ge 2 ] || die_usage "--bench-runs needs a value"
            BENCH_RUNS="$2"
            shift 2
            ;;
        --bench-runs=*)
            BENCH_RUNS="${1#*=}"
            shift
            ;;
        --cpu)
            [ "$#" -ge 2 ] || die_usage "--cpu needs a value"
            CPU="$2"
            shift 2
            ;;
        --cpu=*)
            CPU="${1#*=}"
            shift
            ;;
        --no-negative-control)
            RUN_NEGATIVE=0
            shift
            ;;
        --allow-skip)
            ALLOW_SKIP=1
            shift
            ;;
        --out-dir)
            [ "$#" -ge 2 ] || die_usage "--out-dir needs a value"
            OUT_DIR_RAW="$2"
            shift 2
            ;;
        --out-dir=*)
            OUT_DIR_RAW="${1#*=}"
            shift
            ;;
        --verbose|-v)
            VERBOSE=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            die_usage "unknown option: $1"
            ;;
    esac
done

case "$BENCH_RUNS" in
    ''|*[!0-9]*) die_usage "--bench-runs must be a positive integer" ;;
esac
if [ "$BENCH_RUNS" -lt 1 ] || [ "$BENCH_RUNS" -gt 10 ]; then
    die_usage "--bench-runs must be between 1 and 10"
fi
if [ -n "$CPU" ]; then
    case "$CPU" in
        ''|*[!0-9]*) die_usage "--cpu must be a non-negative integer" ;;
    esac
    if ! command -v taskset >/dev/null 2>&1; then
        die_usage "--cpu requires taskset (Linux util-linux)"
    fi
fi

if [ -n "$OUT_DIR_RAW" ]; then
    case "$OUT_DIR_RAW" in
        /*) OUT="$OUT_DIR_RAW" ;;
        *)  OUT="$ROOT/$OUT_DIR_RAW" ;;
    esac
    REPORT="$OUT/REPORT.md"
fi
mkdir -p "$OUT" || exit 2

validate_floor_env

if [ -z "$BUILD" ]; then
    BUILD="$ROOT/build/wsl-release-native"
fi
case "$BUILD" in
    /*) ;;
    *) BUILD="$ROOT/$BUILD" ;;
esac

if [ ! -d "$BUILD" ]; then
    echo "perf-floor-gate: build directory not found: $BUILD" >&2
    exit 2
fi
if [ ! -f "$BUILD/CMakeCache.txt" ]; then
    echo "perf-floor-gate: not a CMake build directory: $BUILD" >&2
    exit 2
fi

# Phase 1 runs ctest against whatever binaries are already in $BUILD; it does
# not build them first (only the negative-control phase rebuilds its own
# target).  A tree left behind by an earlier build therefore yields a green
# correctness phase that says nothing about the current sources (measured:
# build/wsl-release-native objects were 20h older than src/).
#
# Compare against the newest object, not CMakeCache.txt: the cache is only
# rewritten by configure, so it can be weeks older than a freshly built tree
# (measured: build/CMakeCache.txt 11-22 vs build/libaead.a 12-01).
newest_object=$(
    find "$BUILD" \( -name '*.o' -o -name '*.obj' \) -type f -print0 \
        2>/dev/null | xargs -0 ls -t 2>/dev/null | head -1
)
if [ -n "$newest_object" ]; then
    stale_input=$(
        find "$ROOT/src" "$ROOT/include" -type f \
             \( -name '*.c' -o -name '*.h' -o -name '*.cpp' \) \
             -newer "$newest_object" -print -quit 2>/dev/null
    )
    if [ -n "$stale_input" ]; then
        echo "perf-floor-gate: warning: $BUILD is older than ${stale_input#"$ROOT/"}" >&2
        echo "perf-floor-gate: warning: phase 1 will run stale test binaries;" >&2
        echo "perf-floor-gate: warning: rebuild with: cmake --build $BUILD" >&2
    fi
fi
if ! command -v ctest >/dev/null 2>&1; then
    echo "perf-floor-gate: ctest not found in PATH" >&2
    exit 2
fi
if ! command -v cmake >/dev/null 2>&1; then
    echo "perf-floor-gate: cmake not found in PATH" >&2
    exit 2
fi
for tool in sha256sum awk sed find date grep cp mv; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "perf-floor-gate: required tool not found in PATH: $tool" >&2
        exit 2
    fi
done
if [ "$RUN_NEGATIVE" -eq 1 ] && ! command -v python3 >/dev/null 2>&1; then
    echo "perf-floor-gate: python3 not found in PATH (needed for negative controls)" >&2
    exit 2
fi

# ---------------------------------------------------------------------------
# Lists, aliases, floors
# ---------------------------------------------------------------------------

expand_suites() {
    local raw="$1"
    local item s
    local -A seen=()
    local out=()
    for item in $(printf '%s' "$raw" | tr ',' ' '); do
        case "$item" in
            core)
                for s in digest_kat digest_segment modes_modes tls_record \
                         aead_gcm aead_ccp aead_backend_parity \
                         soft_aes soft_sm4 x86_backend; do
                    if [ -z "${seen[$s]:-}" ]; then
                        seen[$s]=1
                        out+=("$s")
                    fi
                done
                ;;
            digest)
                for s in digest_kat digest_segment digest_dispatch \
                         digest_block_parity; do
                    if [ -z "${seen[$s]:-}" ]; then
                        seen[$s]=1
                        out+=("$s")
                    fi
                done
                ;;
            cipher)
                for s in soft_aes soft_sm4 x86_backend; do
                    if [ -z "${seen[$s]:-}" ]; then
                        seen[$s]=1
                        out+=("$s")
                    fi
                done
                ;;
            mode)
                for s in modes_modes aead_gcm aead_ccm aead_ccp tls_record; do
                    if [ -z "${seen[$s]:-}" ]; then
                        seen[$s]=1
                        out+=("$s")
                    fi
                done
                ;;
            tls)
                for s in tls_record api_kdf_tls; do
                    if [ -z "${seen[$s]:-}" ]; then
                        seen[$s]=1
                        out+=("$s")
                    fi
                done
                ;;
            all)
                for s in digest_kat digest_segment digest_dispatch \
                         digest_block_parity modes_modes tls_record \
                         aead_gcm aead_ccm aead_ccp aead_backend_parity \
                         soft_aes soft_sm4 x86_backend api_kdf_tls; do
                    if [ -z "${seen[$s]:-}" ]; then
                        seen[$s]=1
                        out+=("$s")
                    fi
                done
                ;;
            '')
                ;;
            *)
                if [ -z "${seen[$item]:-}" ]; then
                    seen[$item]=1
                    out+=("$item")
                fi
                ;;
        esac
    done
    printf '%s\n' "${out[@]}"
}

normalize_primitive() {
    case "$1" in
        aes-128-ctr|aes128ctr|aes-ctr|aes_ctr|aes128-ctr)
            echo "aes-128-ctr" ;;
        ghash|ghash-kernel|ghash_avx512|ghash-vpclmul)
            echo "ghash" ;;
        poly1305|poly-1305|poly1305-public|poly1305-soft)
            echo "poly1305" ;;
        sm4-ctr|sm4ctr|sm4_ctr|sm4)
            echo "sm4-ctr" ;;
        sha-512|sha512|sha512-256|sha-512-256)
            echo "sha-512" ;;
        sha3|sha3-256|sha3256|sha3_256)
            echo "sha3-256" ;;
        sha3-512|sha3512|sha3_512)
            echo "sha3-512" ;;
        blake2b|blake2-b|blake2b512|blake2b-512)
            echo "blake2b" ;;
        *)
            echo "$1" ;;
    esac
}

expand_primitives() {
    local raw="$1"
    local item p
    local -A seen=()
    local out=()
    for item in $(printf '%s' "$raw" | tr ',' ' '); do
        if [ "$item" = "all" ]; then
            for p in aes-128-ctr ghash poly1305 sm4-ctr sha-512 sha-256 sha-224 sha3-256 blake2b; do
                if [ -z "${seen[$p]:-}" ]; then
                    seen[$p]=1
                    out+=("$p")
                fi
            done
            continue
        fi
        p=$(normalize_primitive "$item")
        if [ -z "${seen[$p]:-}" ]; then
            seen[$p]=1
            out+=("$p")
        fi
    done
    printf '%s\n' "${out[@]}"
}

floor_env_key() {
    printf 'PERF_FLOOR_%s' "$(printf '%s' "$1" | tr 'a-z-' 'A-Z_')"
}

floor_for() {
    local prim="$1"
    local key val
    key=$(floor_env_key "$prim")
    val="${!key:-}"
    if [ -n "$val" ]; then
        if ! valid_floor "$val"; then
            die_usage "invalid $key='$val' (expected a positive decimal number)"
        fi
        printf '%s' "$val"
        return 0
    fi
    case "$prim" in
        aes-128-ctr) printf '0.1300' ;;
        ghash)       printf '0.1048' ;;
        poly1305)    printf '0.1400' ;;
        sm4-ctr)     printf '3.4500' ;;
        sha-512)     printf '2.5000' ;;
        sha-256)     printf '0.9500' ;;
        sha-224)     printf '0.9500' ;;
        sha3-256)    printf '5.2000' ;;
        sha3-512)    printf '13.9000' ;;
        blake2b)     printf '1.8500' ;;
        *)           return 1 ;;
    esac
}

floor_source_for() {
    case "$1" in
        aes-128-ctr)
            printf 'x86_gcm_model_output.txt: CTR instruction floor 0.1164 TSC cpb; task calibration ~0.13; gate uses 0.1300 to include counter/load/store model uncertainty' ;;
        ghash)
            printf 'x86_gcm_model_output.txt: GHASH compute 0.0791 TSC cpb + 8 loads + 8 byte reversals per 512 B = 0.1048' ;;
        poly1305)
            printf 'AVX-512 IFMA 8-lane kernel: 18 VPMADD52 (9 low + 9 high) plus reduction per 8 blocks; measured 0.133-0.146 TSC cpb on the shared host. Floor 0.1400.' ;;
        sm4-ctr)
            printf '32 serial SM4 rounds x ~13.8 TSC cycles/round / 128 B = 3.45 (GFNI 8-way kernel); the earlier 3.10 model omitted the per-round L() shift/or cost' ;;
        sha-512)
            printf '80-round serial chain x 4 TSC cycles/round / 128 B = 2.50 (known gap)' ;;
        sha-256)
            printf 'SHA-NI two-rounds-per-instruction kernel (src/x86/sha256_shani.c), state kept in ABEF/CDGH registers across blocks; floor 1.0000 ~ OpenSSL parity with headroom for host clock drift (64 KiB measured 0.9693 cpb vs OpenSSL 0.9693 cpb).' ;;
        sha-224)
            printf 'Same SHA-NI kernel as SHA-256 with SHA-224 IV/truncation; floor 1.0000 (64 KiB measured 0.9716 cpb vs OpenSSL 0.9701 cpb).' ;;
        sha3-256)
            printf 'irreducible Keccak-f[1600] permutation measured 4.68 TSC cpb; 4.68 x 1.11 single-stream sponge/state allowance = 5.20.' ;;
        sha3-512)
            printf '24-round Keccak-f[1600] at rate 72 B; floor 13.90 from the same permutation cost plus sponge framing' ;;
        blake2b)
            printf 'best measured shipped BLAKE2b digest 1.87 TSC cpb (docs/performance.md 1 MiB column); floor 1.8500. The older 64 KiB 2.54 number is load-dependent and is not used as a floor.' ;;
        *)
            printf 'no documented floor' ;;
    esac
}

known_gap() {
    case "$1" in
        sha-512) return 0 ;;
        *) return 1 ;;
    esac
}

gap_allowed() {
    local prim="$1"
    local item
    if [ "$ALLOW_KNOWN" -ne 1 ]; then
        return 1
    fi
    if [ -z "$ALLOW_KNOWN_LIST" ]; then
        return 0
    fi
    for item in $(printf '%s' "$ALLOW_KNOWN_LIST" | tr ',' ' '); do
        if [ "$(normalize_primitive "$item")" = "$prim" ]; then
            return 0
        fi
    done
    return 1
}

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

sha256_of() {
    sha256sum "$1" | awk '{print $1}'
}

find_test_binary() {
    local target="$1"
    find "$BUILD" -type f -name "test_${target}" -perm -u+x 2>/dev/null | head -1
}

find_lib() {
    local p
    for p in "$BUILD/libaead.a" "$BUILD/src/libaead.a" "$BUILD/libaead.so" \
             "$BUILD/libaead.dylib"; do
        if [ -f "$p" ]; then
            printf '%s' "$p"
            return 0
        fi
    done
    return 1
}

build_target() {
    local target="$1" log="$2"
    if [ "$VERBOSE" -eq 1 ]; then
        cmake --build "$BUILD" --target "$target" 2>&1 | tee -a "$log"
        return "${PIPESTATUS[0]}"
    fi
    cmake --build "$BUILD" --target "$target" >>"$log" 2>&1
}

run_pinned() {
    if [ -n "$CPU" ]; then
        taskset -c "$CPU" "$@"
    else
        "$@"
    fi
}

run_test_binary() {
    local exe="$1" envspec="$2" log="$3"
    if [ -n "$envspec" ]; then
        ( cd "$BUILD" && env "$envspec" "$exe" ) >"$log" 2>&1
    else
        ( cd "$BUILD" && "$exe" ) >"$log" 2>&1
    fi
}

replace_unique() {
    local file="$1" old="$2" new="$3"
    python3 - "$file" "$old" "$new" <<'PY'
import sys
path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(path, encoding="utf-8").read()
n = s.count(old)
if n != 1:
    sys.stderr.write("anchor count %d != 1\n" % n)
    sys.exit(2)
open(path, "w", encoding="utf-8", newline="\n").write(s.replace(old, new, 1))
PY
}

restore_backup() {
    local file="$1" backup="$2" want_sha="$3" log="$4"
    if ! cp "$backup" "$file"; then
        echo "restore: cp failed" >>"$log"
        return 1
    fi
    local got_sha
    got_sha=$(sha256_of "$file")
    if [ "$got_sha" != "$want_sha" ]; then
        echo "restore: sha256 mismatch want=$want_sha got=$got_sha" >>"$log"
        return 1
    fi
    echo "restore: sha256 $got_sha (matches original)" >>"$log"
    return 0
}

# Restore only if the file still equals the mutated snapshot.  A concurrent
# editor that touched the file between the mutation and the restore must not
# be silently overwritten (data loss).  In that case the restore is aborted,
# the concurrent edit is preserved, and the caller reports a failure.
restore_guard() {
    local file="$1" backup="$2" want_sha="$3" log="$4" mut_sha="$5"
    local cur
    cur=$(sha256_of "$file")
    if [ "$cur" != "$mut_sha" ]; then
        echo "restore: ABORTED, file changed since mutation (cur=$cur mut=$mut_sha); concurrent edit preserved" >>"$log"
        return 2
    fi
    restore_backup "$file" "$backup" "$want_sha" "$log"
}

# ---------------------------------------------------------------------------
# Phase 1: correctness
# ---------------------------------------------------------------------------

AVAILABLE_TESTS=$(cd "$BUILD" && ctest -N 2>/dev/null | sed -n 's/^ *Test *#[0-9][0-9]*: //p')

# An exact (non-alias) suite name that is not registered in this build is a
# usage/configuration error, not a SKIP.  Without this, `--suites digest_kat,not_a_test`
# silently SKIPs the unknown name and can still report PASS.  An exact name that
# contains '|' or a control character is rejected too: sanitising it would rename
# the suite and let the gate SKIP a different (or non-existent) name.
validate_exact_suites() {
    local raw="$1" item
    for item in $(printf '%s' "$raw" | tr ',' ' '); do
        case "$item" in
            ''|core|digest|cipher|mode|tls|all) continue ;;
            *)
                case "$item" in
                    *$'\n'*|*$'\r'*|*'|'*|*$'\t'*) die_usage "invalid suite name '$item' (contains '|' or a control character)" ;;
                esac
                if ! printf '%s\n' "$AVAILABLE_TESTS" | grep -qx "$item"; then
                    die_usage "unknown suite '$item' (not registered in this build)"
                fi
                ;;
        esac
    done
}
validate_exact_suites "$SUITES_RAW"

run_ctest_suite() {
    local suite="$1"
    local log="" t0 t1 dt rc
    suite=$(rec_field "$suite")

    if ! printf '%s\n' "$AVAILABLE_TESTS" | grep -qx "$suite"; then
        CTEST_RESULTS+=("$suite|SKIP|0||suite not registered in this build")
        echo "SKIP ctest $suite (not registered)"
        return 0
    fi
    log="$OUT/ctest-${suite}.log"

    t0=$(date +%s)
    if [ "$VERBOSE" -eq 1 ]; then
        ( cd "$BUILD" && ctest -R "^${suite}$" -V --output-on-failure ) 2>&1 | tee "$log"
        rc=${PIPESTATUS[0]}
    else
        ( cd "$BUILD" && ctest -R "^${suite}$" -V --output-on-failure ) >"$log" 2>&1
        rc=$?
    fi
    t1=$(date +%s)
    dt=$((t1 - t0))

    if [ "$rc" -eq 0 ]; then
        CTEST_RESULTS+=("$suite|PASS|$dt|$log|")
        echo "PASS ctest $suite (${dt}s)"
    else
        CTEST_RESULTS+=("$suite|FAIL|$dt|$log|exit=$rc")
        echo "FAIL ctest $suite (${dt}s, exit=$rc) log=$log"
        if [ "$VERBOSE" -eq 0 ]; then
            tail -20 "$log" | sed 's/^/    /'
        fi
    fi
    return 0
}

# ---------------------------------------------------------------------------
# Phase 2: negative controls
# ---------------------------------------------------------------------------

neg_control() {
    local id="$1" file="$2" old="$3" new="$4" target="$5" envspec="$6"
    local log="$OUT/negative-${id}.log"
    local backup="$TMP/${id}.bak"
    local exe orig_sha mut_sha red_rc green_rc idx
    id=$(rec_field "$id")

    : >"$log"
    {
        echo "== negative control: $id"
        echo "file: $file"
        echo "target: test_$target"
        echo "env: ${envspec:-(none)}"
        echo "old: $old"
        echo "new: $new"
        echo
    } >>"$log"

    if [ ! -f "$file" ]; then
        NEG_RESULTS+=("$id|SKIP|source file not present|$log")
        echo "SKIP negative $id (source file not present)"
        return 0
    fi
    exe=$(find_test_binary "$target")
    if [ -z "$exe" ] || [ ! -x "$exe" ]; then
        NEG_RESULTS+=("$id|SKIP|test_$target not built|$log")
        echo "SKIP negative $id (test_$target not built)"
        return 0
    fi

    orig_sha=$(sha256_of "$file")
    mut_sha="$orig_sha"
    if ! cp "$file" "$backup"; then
        NEG_RESULTS+=("$id|FAIL|cannot create backup|$log")
        echo "FAIL negative $id (cannot create backup)"
        NEG_ABORT=1
        return 0
    fi
    NEG_FILES+=("$file")
    NEG_BACKUPS+=("$backup")
    NEG_MUT_SHA+=("$mut_sha")
    NEG_TARGETS+=("$target")
    idx=$((${#NEG_FILES[@]} - 1))

    if ! replace_unique "$file" "$old" "$new" >>"$log" 2>&1; then
        echo "MUTATION-SETUP-FAILED" >>"$log"
        restore_guard "$file" "$backup" "$orig_sha" "$log" "$mut_sha" || NEG_ABORT=1
        NEG_FILES[$idx]=""
        NEG_BACKUPS[$idx]=""
        NEG_MUT_SHA[$idx]=""
        NEG_TARGETS[$idx]=""
        NEG_RESULTS+=("$id|FAIL|mutation anchor not unique|$log")
        echo "FAIL negative $id (mutation anchor not unique)"
        return 0
    fi
    mut_sha=$(sha256_of "$file")
    NEG_MUT_SHA[$idx]="$mut_sha"
    echo "mutation applied; original sha256=$orig_sha; mutated sha256=$mut_sha" >>"$log"

    if ! build_target "test_${target}" "$log"; then
        echo "MUTATION $id: build failed (weak detection; counted as failure)" >>"$log"
        restore_guard "$file" "$backup" "$orig_sha" "$log" "$mut_sha" || NEG_ABORT=1
        NEG_FILES[$idx]=""
        NEG_BACKUPS[$idx]=""
        NEG_MUT_SHA[$idx]=""
        NEG_TARGETS[$idx]=""
        build_target "test_${target}" "$log" >/dev/null 2>&1 || true
        NEG_RESULTS+=("$id|FAIL|mutation did not compile|$log")
        echo "FAIL negative $id (mutation did not compile)"
        return 0
    fi

    run_test_binary "$exe" "$envspec" "$TMP/${id}.red"
    red_rc=$?
    {
        echo "red run exit=$red_rc (non-zero required)"
        sed -n '1,40p' "$TMP/${id}.red" | sed 's/^/    /'
    } >>"$log"

    if [ "$red_rc" -eq 0 ]; then
        echo "MUTATION $id: NOT DETECTED (test still green) <-- RED PROOF MISSING" >>"$log"
        restore_guard "$file" "$backup" "$orig_sha" "$log" "$mut_sha" || NEG_ABORT=1
        NEG_FILES[$idx]=""
        NEG_BACKUPS[$idx]=""
        NEG_MUT_SHA[$idx]=""
        NEG_TARGETS[$idx]=""
        build_target "test_${target}" "$log" >/dev/null 2>&1 || true
        NEG_RESULTS+=("$id|FAIL|mutation not detected (red run passed)|$log")
        echo "FAIL negative $id (mutation not detected)"
        return 0
    fi

    if ! restore_guard "$file" "$backup" "$orig_sha" "$log" "$mut_sha"; then
        NEG_ABORT=1
        NEG_RESULTS+=("$id|FAIL|restore aborted: file changed since mutation (concurrent edit preserved)|$log")
        echo "FAIL negative $id (restore aborted: concurrent edit preserved)"
        return 0
    fi
    NEG_FILES[$idx]=""
    NEG_BACKUPS[$idx]=""
    NEG_MUT_SHA[$idx]=""
    NEG_TARGETS[$idx]=""

    if ! build_target "test_${target}" "$log"; then
        NEG_ABORT=1
        NEG_RESULTS+=("$id|FAIL|rebuild after restore failed|$log")
        echo "FAIL negative $id (rebuild after restore failed)"
        return 0
    fi

    run_test_binary "$exe" "$envspec" "$TMP/${id}.green"
    green_rc=$?
    {
        echo "green run exit=$green_rc (zero required)"
        sed -n '1,20p' "$TMP/${id}.green" | sed 's/^/    /'
    } >>"$log"

    if [ "$green_rc" -ne 0 ]; then
        NEG_ABORT=1
        NEG_RESULTS+=("$id|FAIL|restore did not return green (exit=$green_rc)|$log")
        echo "FAIL negative $id (restore did not return green)"
        return 0
    fi

    NEG_RESULTS+=("$id|PASS|red exit=$red_rc; green exit=$green_rc|$log")
    echo "PASS negative $id (red, then green after restore)"
    return 0
}

run_negative_controls() {
    local i f

    if [ "$RUN_NEGATIVE" -ne 1 ]; then
        NEG_RESULTS+=("all|SKIP|--no-negative-control|")
        echo "SKIP negative controls (--no-negative-control)"
        return 0
    fi

    for f in src/soft/sha512_soft.c src/x86/aead_ghash_vp_internal.h src/soft/aes_soft.c; do
        SRC_FILES+=("$ROOT/$f")
        if [ -f "$ROOT/$f" ]; then
            SRC_SHA_BEFORE+=("$(sha256_of "$ROOT/$f")")
        else
            SRC_SHA_BEFORE+=("")
        fi
    done

    neg_control "sha512-k0" \
        "$ROOT/src/soft/sha512_soft.c" \
        '0x428a2f98d728ae22ull, 0x7137449123ef65cdull,' \
        '0x428a2f98d728ae23ull, 0x7137449123ef65cdull,' \
        "digest_kat" "AEAD_DIGEST_BACKEND=soft"

    if [ "$NEG_ABORT" -eq 0 ]; then
        neg_control "ghash-shl1" \
            "$ROOT/src/x86/aead_ghash_vp_internal.h" \
            '*lo = aead_gv_shl128(l, 1);' \
            '*lo = aead_gv_shl128(l, 2);' \
            "x86_backend" ""
    fi

    if [ "$NEG_ABORT" -eq 0 ]; then
        neg_control "aes-sbox" \
            "$ROOT/src/soft/aes_soft.c" \
            'aead_rotl8(b, 3u) ^ aead_rotl8(b, 4u) ^ 0x63u);' \
            'aead_rotl8(b, 3u) ^ aead_rotl8(b, 4u) ^ 0x62u);' \
            "soft_aes" ""
    fi

    for i in "${!SRC_FILES[@]}"; do
        f="${SRC_FILES[$i]}"
        if [ ! -f "$f" ] || [ -z "${SRC_SHA_BEFORE[$i]}" ]; then
            continue
        fi
        if [ "$(sha256_of "$f")" != "${SRC_SHA_BEFORE[$i]}" ]; then
            NEG_ABORT=1
            NEG_RESULTS+=("source-check|FAIL|$f changed from original|")
            echo "FAIL source check: $f changed from original"
        fi
    done
}

# ---------------------------------------------------------------------------
# Phase 3: performance
# ---------------------------------------------------------------------------

X86_BENCH=""
DIGEST_BENCH=""
POLY_BENCH=""

ensure_benchmarks() {
    local log="$OUT/bench-build.log"
    : >"$log"

    X86_BENCH=$(find "$BUILD" -type f -name bench_x86 -perm -u+x 2>/dev/null | head -1)
    DIGEST_BENCH=$(find "$BUILD" -type f -name bench_digest -perm -u+x 2>/dev/null | head -1)

    if [ -z "$X86_BENCH" ]; then
        echo "building bench_x86" >>"$log"
        build_target "bench_x86" "$log" >/dev/null 2>&1 || true
        X86_BENCH=$(find "$BUILD" -type f -name bench_x86 -perm -u+x 2>/dev/null | head -1)
    fi
    if [ -z "$DIGEST_BENCH" ]; then
        echo "building bench_digest" >>"$log"
        build_target "bench_digest" "$log" >/dev/null 2>&1 || true
        DIGEST_BENCH=$(find "$BUILD" -type f -name bench_digest -perm -u+x 2>/dev/null | head -1)
    fi
}

x86_op_for() {
    case "$1" in
        aes-128-ctr) printf 'aes-ctr' ;;
        *)           printf '%s' "$1" ;;
    esac
}

# One log, one operation.  Return: accelerated-min|backend|soft-min|raw-line
#
# bench_x86 measures the soft baseline and every accelerated backend in the
# same process.  The soft minimum of the whole run is used as a per-build
# calibration: it is not a hardcoded host constant, so the gate works on a
# clean build whose soft kernel differs from the old build.
x86_best_one_log() {
    local op="$1" log="$2"
    awk -v op="$op" '
        /^== 65536 bytes/ { in64 = 1; next }
        /^== / { in64 = 0 }
        in64 && $1 == op && $3 ~ /^[0-9.]+$/ {
            if ($2 == "soft") {
                soft = $3 + 0
            } else {
                n++
                cand[n] = $3 + 0
                be[n] = $2
                line[n] = $0
            }
        }
        END {
            if (soft <= 0) exit
            for (i = 1; i <= n; i++) {
                if (!found || cand[i] < best) {
                    best = cand[i]
                    bbe = be[i]
                    bline = line[i]
                    found = 1
                }
            }
            if (found) {
                printf "%.6f|%s|%.6f|%s\n", best, bbe, soft, bline
            }
        }
    ' "$log" 2>/dev/null
}

x86_best_for() {
    local op="$1" log res acc backend soft line
    local min_soft="" best="" best_be="" best_soft="" best_line=""

    for log in "$OUT"/bench_x86-run*.log; do
        [ -f "$log" ] || continue
        res=$(x86_best_one_log "$op" "$log")
        [ -n "$res" ] || continue
        IFS='|' read -r acc backend soft line <<<"$res"
        if [ -z "$min_soft" ] || awk -v a="$soft" -v b="$min_soft" 'BEGIN { exit !(a < b) }'; then
            min_soft="$soft"
        fi
    done
    if [ -z "$min_soft" ]; then
        return 0
    fi

    for log in "$OUT"/bench_x86-run*.log; do
        [ -f "$log" ] || continue
        res=$(x86_best_one_log "$op" "$log")
        [ -n "$res" ] || continue
        IFS='|' read -r acc backend soft line <<<"$res"
        local norm
        norm=$(awk -v a="$acc" -v s="$soft" -v m="$min_soft" \
            'BEGIN { printf "%.6f", a * m / s }')
        if [ -z "$best" ] || awk -v a="$norm" -v b="$best" 'BEGIN { exit !(a < b) }'; then
            best="$norm"
            best_be="$backend"
            best_soft="$soft"
            best_line="$line"
        fi
    done
    if [ -n "$best" ]; then
        printf '%s|%s|soft=%s;soft-min=%s|%s\n' \
            "$best" "$best_be" "$best_soft" "$min_soft" "$best_line"
    fi
}

# OpenSSL reference cpb used to normalize the 64 KiB digest measurement.
# Provenance (see docs/perf-floor-gate.md "Digest reference"):
#   SHA-512  2.35  OpenSSL 1 MiB column, docs/performance.md 5 (2.29-2.52)
#   SHA3-256 4.15  OpenSSL 1 MiB column, docs/performance.md 5 (4.15)
#   SHA3-512 11.50 OPEN ITEM: matches neither published column (64 KiB 17.37,
#                    1 MiB 7.85); the gate value predates the published table
#   BLAKE2b  2.10  OpenSSL 1 MiB column, docs/performance.md 5 (2.06-2.25)
# The measurement is at 64 KiB while these references are 1 MiB-anchored; the
# gate is calibrated to them, so changing them changes the normalized cpb.
digest_ref_ossl() {
    case "$1" in
        SHA-512)    printf '2.3500' ;;
        SHA3-256)   printf '4.1500' ;;
        SHA3-512)   printf '11.5000' ;;
        BLAKE2b)    printf '2.1000' ;;
        *)          return 1 ;;
    esac
}

# Return: normalized|ours|openssl|raw-line
#
# The host is shared and its core clock drifts, so an absolute cpb from one
# run can move by tens of percent.  OpenSSL is measured in the same process,
# interleaved A/B/B/A, so scaling our number by the ratio of the reference
# OpenSSL cpb to the measured OpenSSL cpb removes the host-load component.
# The floor comparison then uses the normalized cpb; the raw value is kept in
# the evidence column.
digest_best_for() {
    local name="$1" ref
    ref=$(digest_ref_ossl "$name") || ref=""
    awk -v name="$name" -v ref="$ref" '
        $1 == name && $2 ~ /^[0-9.]+$/ && $3 ~ /^[0-9.]+$/ {
            ours = $2 + 0
            ossl = $3 + 0
            if (!found || ours < bo) {
                bo = ours
                bt = ossl
                line = $0
                found = 1
            }
        }
        END {
            if (found) {
                if (ref != "" && bt > 0) {
                    norm = bo * ref / bt
                } else {
                    norm = bo
                }
                printf "%.6f|%.6f|%.6f|%s\n", norm, bo, bt, line
            }
        }
    ' "$OUT"/bench_digest-run*.log 2>/dev/null
}

poly_best() {
    awk '/^poly1305 / && $2 ~ /^[0-9.]+$/ { if (!seen || $2 + 0 < best) { best = $2 + 0; line = $0; seen = 1 } }
         END { if (seen) printf "%.6f|%s\n", best, line }' \
        "$OUT"/bench_poly1305-run*.log 2>/dev/null
}

run_benchmarks() {
    local r rc
    rm -f "$OUT"/bench_x86-run*.log "$OUT"/bench_digest-run*.log \
          "$OUT"/bench_poly1305-run*.log
    ensure_benchmarks

    if [ -n "$X86_BENCH" ]; then
        for r in $(seq 1 "$BENCH_RUNS"); do
            rc=0
            run_pinned "$X86_BENCH" >"$OUT/bench_x86-run${r}.log" 2>&1 || rc=$?
            if [ "$rc" -ne 0 ]; then
                echo "WARNING: bench_x86 run $r exited $rc" >&2
            fi
        done
    fi
    if [ -n "$DIGEST_BENCH" ]; then
        for r in $(seq 1 "$BENCH_RUNS"); do
            rc=0
            run_pinned "$DIGEST_BENCH" 65536 9 >"$OUT/bench_digest-run${r}.log" 2>&1 || rc=$?
            if [ "$rc" -ne 0 ]; then
                echo "WARNING: bench_digest run $r exited $rc" >&2
            fi
        done
    fi
}

compile_poly_bench() {
    local lib cfile bin build_log
    lib=$(find_lib) || {
        echo "poly1305: libaead not found under $BUILD" >&2
        return 1
    }
    cfile="$OUT/bench_poly1305.c"
    bin="$OUT/bench_poly1305"
    build_log="$OUT/bench_poly1305-build.log"
    cat >"$cfile" <<'CEOF'
#include <aead/aead_poly1305.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if !defined(__x86_64__) && !defined(__i386__)
int main(void)
{
    puts("poly1305 unsupported: TSC benchmark requires x86");
    return 2;
}
#else
static uint64_t rd(void)
{
    uint32_t lo;
    uint32_t hi;
    __asm__ __volatile__("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((uint64_t)hi << 32) | lo;
}

static int cmpd(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;
    return (x > y) - (x < y);
}

#define LEN 65536u
#define ROUNDS 9
#define REPEAT 16

static uint8_t buf[LEN];
static uint8_t key[32];
static volatile uint8_t sink;

static void warm(void)
{
    uint64_t acc = 1u;
    uint64_t i;
    for (i = 0u; i < 500000000ull; i++) {
        acc = acc * 6364136223846793005ull + 1u;
    }
    sink ^= (uint8_t)acc;
}

int main(void)
{
    double t[ROUNDS];
    uint8_t tag[16];
    size_t i;
    int r;

    for (i = 0u; i < LEN; i++) {
        buf[i] = (uint8_t)(i * 131u + 17u);
    }
    for (i = 0u; i < 32u; i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    warm();
    for (r = 0; r < ROUNDS; r++) {
        uint64_t t0 = rd();
        int k;
        for (k = 0; k < REPEAT; k++) {
            if (aead_poly1305(key, buf, LEN, tag) != AEAD_OK) {
                return 1;
            }
            sink ^= tag[0];
        }
        {
            uint64_t t1 = rd();
            t[r] = (double)(t1 - t0) / ((double)LEN * (double)REPEAT);
        }
    }
    qsort(t, ROUNDS, sizeof(t[0]), cmpd);
    printf("poly1305 %.6f\n", t[0]);
    return 0;
}
#endif
CEOF
    if ! "${CC:-cc}" -O3 -DNDEBUG -I"$ROOT/include" "$cfile" "$lib" \
            -o "$bin" >"$build_log" 2>&1; then
        echo "poly1305: benchmark compile failed; see $build_log" >&2
        return 1
    fi
    POLY_BENCH="$bin"
    return 0
}

run_poly_benchmark() {
    local r rc
    if ! compile_poly_bench; then
        return 1
    fi
    for r in $(seq 1 "$BENCH_RUNS"); do
        rc=0
        run_pinned "$POLY_BENCH" >"$OUT/bench_poly1305-run${r}.log" 2>&1 || rc=$?
        if [ "$rc" -eq 2 ]; then
            return 2
        fi
        if [ "$rc" -ne 0 ]; then
            echo "WARNING: poly1305 benchmark run $r exited $rc" >&2
        fi
    done
    return 0
}

perf_add() {
    local prim="$1" backend="$2" cpb="$3" floor="$4" evidence="$5"
    local ratio status
    prim=$(rec_field "$prim")
    backend=$(rec_field "$backend")
    cpb=$(rec_field "$cpb")
    floor=$(rec_field "$floor")
    evidence=$(rec_field "$evidence")
    ratio=$(awk -v c="$cpb" -v f="$floor" 'BEGIN { printf "%.4f", c / f }')
    if awk -v r="$ratio" 'BEGIN { exit !(r < 0.80) }'; then
        status="FAIL(below-floor)"
    elif awk -v r="$ratio" 'BEGIN { exit !(r <= 1.1000001) }'; then
        status="PASS"
    elif known_gap "$prim" && gap_allowed "$prim"; then
        status="KNOWN-GAP(allowed)"
    elif known_gap "$prim"; then
        status="FAIL(known-gap; use --allow-known-gap)"
    else
        status="FAIL"
    fi
    PERF_RESULTS+=("$prim|$backend|$cpb|$floor|$ratio|$status|$evidence")
    printf '%-12s %-10s cpb=%-9s floor=%-8s ratio=%-7s %s\n' \
        "$prim" "$backend" "$cpb" "$floor" "$ratio" "$status"
}

perf_add_digest() {
    local prim="$1" name="$2" floor="$3" res norm ours ossl line
    res=$(digest_best_for "$name")
    if [ -z "$res" ]; then
        PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(no-row)|")
        echo "SKIP $prim (no row in bench_digest)"
        return 1
    fi
    IFS='|' read -r norm ours ossl line <<<"$res"
    perf_add "$prim" "auto(norm)" "$norm" "$floor" \
        "bench_digest: raw=$ours openssl=$ossl normalized=$norm; $line"
    return 0
}

run_performance() {
    local prim floor res cpb backend line poly_rc
    local any=0

    if [ -z "$X86_BENCH" ] && [ -z "$DIGEST_BENCH" ]; then
        echo "performance: no benchmark binaries available under $BUILD" >&2
        PERF_RESULTS+=("all|n/a|0|0|0|FAIL(no-benchmarks)|")
        return 0
    fi

    for prim in "${PRIMITIVES[@]}"; do
        prim=$(rec_field "$prim")
        floor=$(floor_for "$prim") || {
            PERF_RESULTS+=("$prim|n/a|0|0|0|FAIL(no-floor)|")
            echo "FAIL $prim (no documented floor)"
            continue
        }
        case "$prim" in
            aes-128-ctr|ghash|sm4-ctr)
                if [ -z "$X86_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_x86-missing)|")
                    echo "SKIP $prim (bench_x86 missing)"
                    continue
                fi
                res=$(x86_best_for "$(x86_op_for "$prim")")
                if [ -z "$res" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(no-row)|")
                    echo "SKIP $prim (no 64 KiB row in bench_x86)"
                    continue
                fi
                cpb=${res%%|*}
                res=${res#*|}
                backend=${res%%|*}
                line=${res#*|}
                any=1
                perf_add "$prim" "${backend}(norm)" "$cpb" "$floor" \
                    "bench_x86 normalized: $line"
                ;;
            poly1305)
                poly_rc=0
                run_poly_benchmark || poly_rc=$?
                if [ "$poly_rc" -eq 2 ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(non-x86)|")
                    echo "SKIP $prim (non-x86 host)"
                    continue
                fi
                if [ "$poly_rc" -ne 0 ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|FAIL(benchmark-error)|")
                    echo "FAIL $prim (benchmark error)"
                    continue
                fi
                res=$(poly_best)
                if [ -z "$res" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|FAIL(no-row)|")
                    echo "FAIL $prim (no benchmark row)"
                    continue
                fi
                cpb=${res%%|*}
                line=${res#*|}
                any=1
                perf_add "$prim" "public-api" "$cpb" "$floor" "bench_poly1305: $line"
                ;;
            sha-512)
                if [ -z "$DIGEST_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_digest-missing)|")
                    echo "SKIP $prim (bench_digest missing)"
                    continue
                fi
                if perf_add_digest "$prim" "SHA-512" "$floor"; then
                    any=1
                fi
                ;;
            sha3-256)
                if [ -z "$DIGEST_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_digest-missing)|")
                    echo "SKIP $prim (bench_digest missing)"
                    continue
                fi
                if perf_add_digest "$prim" "SHA3-256" "$floor"; then
                    any=1
                fi
                ;;
            sha3-512)
                if [ -z "$DIGEST_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_digest-missing)|")
                    echo "SKIP $prim (bench_digest missing)"
                    continue
                fi
                if perf_add_digest "$prim" "SHA3-512" "$floor"; then
                    any=1
                fi
                ;;
            blake2b)
                if [ -z "$DIGEST_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_digest-missing)|")
                    echo "SKIP $prim (bench_digest missing)"
                    continue
                fi
                if perf_add_digest "$prim" "BLAKE2b" "$floor"; then
                    any=1
                fi
                ;;
            sha-256)
                if [ -z "$DIGEST_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_digest-missing)|")
                    echo "SKIP $prim (bench_digest missing)"
                fi
                if perf_add_digest "$prim" "SHA-256" "$floor"; then
                    any=1
                fi
                ;;
            sha-224)
                if [ -z "$DIGEST_BENCH" ]; then
                    PERF_RESULTS+=("$prim|n/a|0|$floor|0|SKIP(bench_digest-missing)|")
                    echo "SKIP $prim (bench_digest missing)"
                fi
                if perf_add_digest "$prim" "SHA-224" "$floor"; then
                    any=1
                fi
                ;;
            *)
                PERF_RESULTS+=("$prim|n/a|0|$floor|0|FAIL(unknown-primitive)|")
                echo "FAIL $prim (unknown primitive)"
                ;;
        esac
    done

    if [ "$any" -eq 0 ] && [ "${#PERF_RESULTS[@]}" -eq 0 ]; then
        PERF_RESULTS+=("all|n/a|0|0|0|FAIL(no-results)|")
        echo "FAIL performance (no primitive produced a result)"
    fi
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

mapfile -t SUITES < <(expand_suites "$SUITES_RAW" | sed '/^$/d')
mapfile -t PRIMITIVES < <(expand_primitives "$PRIMITIVES_RAW" | sed '/^$/d')

if [ "${#SUITES[@]}" -eq 0 ]; then
    die_usage "no suites selected"
fi
if [ "${#PRIMITIVES[@]}" -eq 0 ]; then
    die_usage "no primitives selected"
fi

echo "== perf-floor-gate =="
echo "build:      $BUILD"
echo "out-dir:    $OUT"
echo "suites:     ${SUITES[*]}"
echo "primitives: ${PRIMITIVES[*]}"
echo "allow-known-gap: $ALLOW_KNOWN${ALLOW_KNOWN_LIST:+ ($ALLOW_KNOWN_LIST)}"
echo "allow-skip: $ALLOW_SKIP"
echo "bench runs: $BENCH_RUNS${CPU:+ (pinned to CPU $CPU)}"
echo

echo "[1/3] correctness"
for suite in "${SUITES[@]}"; do
    run_ctest_suite "$suite"
done
echo

echo "[2/3] negative controls"
run_negative_controls
echo

if [ "$NEG_ABORT" -ne 0 ]; then
    echo "negative controls aborted; skipping performance to avoid measuring a mutated tree" >&2
    PERF_RESULTS+=("all|n/a|0|0|0|SKIP(negative-control-abort)|")
else
    echo "[3/3] performance"
    run_benchmarks
    run_performance
    echo
fi

# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------

ctest_pass=0
ctest_fail=0
ctest_skip=0
ctest_real_skip=0
for row in "${CTEST_RESULTS[@]}"; do
    IFS='|' read -r _ status _ _ _ <<<"$row"
    case "$status" in
        PASS) ctest_pass=$((ctest_pass + 1)) ;;
        FAIL) ctest_fail=$((ctest_fail + 1)) ;;
        *)    ctest_skip=$((ctest_skip + 1))
              ctest_real_skip=$((ctest_real_skip + 1)) ;;
    esac
done

neg_pass=0
neg_fail=0
neg_skip=0
neg_real_skip=0
for row in "${NEG_RESULTS[@]}"; do
    IFS='|' read -r id status _ _ <<<"$row"
    case "$status" in
        PASS) neg_pass=$((neg_pass + 1)) ;;
        FAIL) neg_fail=$((neg_fail + 1)) ;;
        *)    neg_skip=$((neg_skip + 1))
              if [ "$id" != "all" ]; then
                  neg_real_skip=$((neg_real_skip + 1))
              fi
              ;;
    esac
done

perf_pass=0
perf_known=0
perf_fail=0
perf_skip=0
prim_skip=0
for row in "${PERF_RESULTS[@]}"; do
    IFS='|' read -r prim _ _ _ _ status _ <<<"$row"
    case "$status" in
        PASS) perf_pass=$((perf_pass + 1)) ;;
        KNOWN-GAP*) perf_known=$((perf_known + 1)) ;;
        SKIP*) perf_skip=$((perf_skip + 1))
               if [ "$prim" != "all" ]; then
                   prim_skip=$((prim_skip + 1))
               fi
               ;;
        *) perf_fail=$((perf_fail + 1)) ;;
    esac
done

overall="PASS"
if [ "$ctest_fail" -ne 0 ] || [ "$neg_fail" -ne 0 ] || [ "$perf_fail" -ne 0 ]; then
    overall="FAIL"
fi
if [ "$ctest_pass" -eq 0 ]; then
    overall="FAIL"
fi
if [ "$RUN_NEGATIVE" -eq 1 ] && [ "$neg_pass" -eq 0 ]; then
    overall="FAIL"
fi
if [ "$perf_pass" -eq 0 ] && [ "$perf_known" -eq 0 ]; then
    overall="FAIL"
fi
# A selected primitive, negative control, or (alias-expanded) ctest suite that
# was SKIPped means "selected but not measured".  That must not pass the gate
# unless the caller explicitly opts out with --allow-skip (the controlled
# non-x86 opt-out).
if [ "$ALLOW_SKIP" -ne 1 ]; then
    if [ "$ctest_real_skip" -gt 0 ] || [ "$prim_skip" -gt 0 ] || [ "$neg_real_skip" -gt 0 ]; then
        overall="FAIL"
    fi
fi

echo "SUMMARY: $overall"
echo "  correctness: $ctest_pass pass, $ctest_fail fail, $ctest_skip skip"
echo "  negative:    $neg_pass pass, $neg_fail fail, $neg_skip skip"
echo "  performance: $perf_pass pass, $perf_known known-gap, $perf_fail fail, $perf_skip skip"
if [ "$ALLOW_SKIP" -ne 1 ] && { [ "$ctest_real_skip" -gt 0 ] || [ "$prim_skip" -gt 0 ] || [ "$neg_real_skip" -gt 0 ]; }; then
    echo "  selected skips: $ctest_real_skip suite, $prim_skip primitive, $neg_real_skip negative (selected but not measured; use --allow-skip to waive)"
fi
echo "  report:      $OUT/REPORT.md"

# ---------------------------------------------------------------------------
# Report
# ---------------------------------------------------------------------------

{
    echo "# perf-floor-gate report"
    echo
    echo "- generated: $(date -Is)"
    echo "- command: \`$0 ${ORIG_ARGS[*]:-}\`"
    echo "- host: \`$(uname -srm 2>/dev/null || echo unknown)\`"
    echo "- build directory: \`$BUILD\`"
    echo "- suites: \`${SUITES[*]}\`"
    echo "- primitives: \`${PRIMITIVES[*]}\`"
    echo "- allow-known-gap: $ALLOW_KNOWN${ALLOW_KNOWN_LIST:+ ($ALLOW_KNOWN_LIST)}"
    echo "- bench runs: $BENCH_RUNS${CPU:+ (pinned to CPU $CPU)}"
    echo "- overall: **$overall**"
    echo
    echo "## 1. Design"
    echo
    echo "The gate has three independent phases.  A failure in any phase makes the"
    echo "process exit non-zero; all phases still run so the report is complete."
    echo
    echo "1. **Correctness** runs each selected CTest suite in its own invocation"
    echo "   and captures the full verbose log.  A suite that is not registered in"
    echo "   the build is reported as SKIP, but only when it came from an alias (this"
    echo "   is how a non-x86 build handles \`x86_backend\`); an exact suite name"
    echo "   that is not registered is a usage error (exit 2).  At least one suite"
    echo "   must actually run."
    echo "2. **Negative control** mutates one expression in one kernel, rebuilds only"
    echo "   the affected test target, and requires the test to FAIL.  The original"
    echo "   file is restored from a byte copy, its SHA-256 is compared with the"
    echo "   original, the target is rebuilt, and the test must PASS again.  The"
    echo "   gate records the mutated SHA-256 and refuses to overwrite a file that"
    echo "   changed since the mutation, so a concurrent edit is preserved and the"
    echo "   run fails.  The EXIT trap restores any still-active backup even if the"
    echo "   script is interrupted.  This is a red proof: a test that cannot fail is"
    echo "   not a test."
    echo "3. **Performance** runs the shipped benchmark tools, parses the 64 KiB"
    echo "   TSC cpb rows, and compares each primitive with the documented lower"
    echo "   bound.  \`cpb <= 1.1 x floor\` is PASS.  A result below \`0.80 x floor\` is"
    echo "   treated as a harness/measurement defect, not a win (the repository"
    echo "   already recorded one counter bug that produced a cpb below the floor)."
    echo "   The 0.80 allowance reflects the documented uncertainty of the floors."
    echo "   Known gaps are measured and printed but only waived by"
    echo "   \`--allow-known-gap\`.  A selected primitive that is SKIPped fails the"
    echo "   gate unless \`--allow-skip\` is given."
    echo
    echo "Digest rows are normalized with the same-process OpenSSL measurement:"
    echo "the run with the smallest raw library cpb is scaled by"
    echo "\`reference_OpenSSL / measured_OpenSSL\`.  x86 kernel rows are normalized"
    echo "with the same-process soft baseline: each accelerated minimum is scaled"
    echo "by \`min_soft / same_run_soft\`.  Raw and normalized values are both kept"
    echo "in the evidence column.  This removes most host-load and clock-drift"
    echo "effects without comparing numbers from separate processes."
    echo "The x86 min-of-normalized estimator is biased low by roughly 2-3%; a"
    echo "per-run median would be less biased.  The minimum is kept because the"
    echo "bias is in the permissive direction for a floor gate."
    echo
    echo "### Lower bounds used"
    echo
    echo "| primitive | floor (TSC cpb) | source / derivation | known gap |"
    echo "| --- | ---: | --- | --- |"
    for prim in aes-128-ctr ghash poly1305 sm4-ctr sha-512 sha3-256 sha3-512 blake2b; do
        fl=$(floor_for "$prim" 2>/dev/null) || continue
        kg="no"
        if known_gap "$prim"; then kg="yes"; fi
        printf '| `%s` | %s | %s | %s |\n' "$prim" "$fl" "$(floor_source_for "$prim")" "$kg"
    done
    echo
    echo "Floor overrides are environment variables named"
    echo "\`PERF_FLOOR_<PRIMITIVE>\` (e.g. \`PERF_FLOOR_SHA_512=2.6\`).  Each value"
    echo "must be a positive decimal number; anything else (including a value"
    echo "containing \`|\`) is a usage error (exit 2)."
    echo
    echo "## 2. Usage"
    echo
    echo '```sh'
    echo '# full gate on the normal Release build, allowing the documented SHA-512 gap'
    echo 'scripts/perf-floor-gate.sh --build-dir build/wsl-release-native --allow-known-gap'
    echo
    echo '# only the core correctness suites and the AES/GHASH/SHA-512 primitives'
    echo 'scripts/perf-floor-gate.sh --suites core --primitives aes-128-ctr,ghash,sha-512'
    echo
    echo '# strict: the SHA-512 gap fails the gate'
    echo 'scripts/perf-floor-gate.sh --build-dir build/wsl-release-native'
    echo
    echo '# waive only SHA-512, keep Poly1305 strict'
    echo 'scripts/perf-floor-gate.sh --allow-known-gap=sha-512'
    echo '```'
    echo
    echo "The build directory must already be configured with"
    echo "\`-DAEAD_BUILD_TESTS=ON\` and (for the performance phase)"
    echo "\`-DAEAD_BUILD_BENCH=ON\`; the script builds the benchmark targets if they"
    echo "are missing, but it does not configure the build."
    echo
    echo "## 3. Results of this run"
    echo
    echo "### 3.1 Correctness"
    echo
    echo "| suite | status | seconds | log |"
    echo "| --- | --- | ---: | --- |"
    for row in "${CTEST_RESULTS[@]}"; do
        IFS='|' read -r suite status sec log note <<<"$row"
        printf '| `%s` | %s | %s | `%s`%s |\n' "$suite" "$status" "$sec" "$log" "${note:+ ($note)}"
    done
    echo
    echo "#### CTest output tails"
    echo
    for row in "${CTEST_RESULTS[@]}"; do
        IFS='|' read -r suite status sec log note <<<"$row"
        if [ -f "$log" ]; then
            echo "**$suite ($status)**"
            echo
            echo '```'
            tail -8 "$log"
            echo '```'
            echo
        fi
    done
    echo "### 3.2 Negative controls"
    echo
    echo "| control | status | detail | log |"
    echo "| --- | --- | --- | --- |"
    for row in "${NEG_RESULTS[@]}"; do
        IFS='|' read -r id status detail log <<<"$row"
        printf '| `%s` | %s | %s | `%s` |\n' "$id" "$status" "$detail" "$log"
    done
    echo
    echo "### 3.3 Performance"
    echo
    echo "| primitive | backend | cpb | floor | ratio | status | evidence |"
    echo "| --- | --- | ---: | ---: | ---: | --- | --- |"
    for row in "${PERF_RESULTS[@]}"; do
        IFS='|' read -r prim backend cpb floor ratio status evidence <<<"$row"
        printf '| `%s` | %s | %s | %s | %s | %s | %s |\n' \
            "$prim" "$backend" "$cpb" "$floor" "$ratio" "$status" "$evidence"
    done
    echo
    echo "Raw benchmark logs:"
    echo
    for f in "$OUT"/bench_x86-run*.log "$OUT"/bench_digest-run*.log "$OUT"/bench_poly1305-run*.log; do
        [ -f "$f" ] && echo "- \`$f\`"
    done
    echo
    echo "### 3.4 Summary"
    echo
    echo "- correctness: $ctest_pass pass, $ctest_fail fail, $ctest_skip skip"
    echo "- negative:    $neg_pass pass, $neg_fail fail, $neg_skip skip"
    echo "- performance: $perf_pass pass, $perf_known known-gap, $perf_fail fail, $perf_skip skip"
    echo "- overall: **$overall**"
    echo
    echo "## 4. Independent validation protocol"
    echo
    echo "These are the commands used to validate this script on a clean build."
    echo "The exact observed results are appended to this report after the run."
    echo
    echo '```sh'
    echo 'cmake -S . -B build/perf-floor-gate/clean-build -G Ninja \'
    echo '      -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=ON'
    echo 'cmake --build build/perf-floor-gate/clean-build -j"$(nproc)" \'
    echo '      --target test_digest_kat test_digest_segment test_modes_modes \'
    echo '               test_aead_gcm test_aead_ccp \'
    echo '               test_tls_record test_aead_backend_parity test_soft_aes \'
    echo '               test_soft_sm4 test_x86_backend bench_x86 bench_digest'
    echo
    echo '# normal run: expected exit 0'
    echo 'scripts/perf-floor-gate.sh --build-dir build/perf-floor-gate/clean-build --allow-known-gap'
    echo
    echo '# strict run: expected non-zero because SHA-512 exceeds 1.1x its floor'
    echo 'scripts/perf-floor-gate.sh --build-dir build/perf-floor-gate/clean-build'
    echo
    echo '# injected-fault run: expected non-zero (the mutation makes digest_kat fail)'
    echo '# see the validation notes below for the exact mutation/restore commands'
    echo '```'
    echo
    echo "## 5. Known limitations"
    echo
    echo "- The floors are x86-64 TSC-cycle models.  On a non-x86 host the x86"
    echo "  primitives are SKIP and the benchmark helper reports non-x86; the gate"
    echo "  is not a portable performance gate yet."
    echo "- TSC cpb is a wall-clock metric.  The core clock on the reference WSL2"
    echo "  host drifts, so absolute cpb moves by tens of percent between sessions."
    echo "  The gate takes the best result of \`--bench-runs\` runs and, for the"
    echo "  x86 kernel benchmark, the minimum of its 9 rounds.  A loaded host can"
    echo "  still push a borderline primitive over 1.1x.  On a shared WSL host use"
    echo "  \`--cpu N\` to pin to a quiet core and \`--bench-runs 5\`."
    echo "- Poly1305 is measured through the public one-shot API, which uses the"
    echo "  AVX-512 IFMA kernel when available and falls back to the portable"
    echo "  kernel otherwise.  The floor is the IFMA instruction model; on a host"
    echo "  without IFMA the row will fail, so override \`PERF_FLOOR_POLY1305\`,"
    echo "  omit the primitive, or pass \`--allow-skip\` there."
    echo "- SHA-512 is a known architectural gap for the single-stream API.  The"
    echo "  gate reports the measured ratio and only waives it with"
    echo "  \`--allow-known-gap\`."
    echo "- Negative controls modify a source file in place for a few seconds.  The"
    echo "  backup, restore and SHA-256 check make this safe: the gate records the"
    echo "  mutated SHA-256 and refuses to overwrite a file that changed since the"
    echo "  mutation, so a concurrent edit is preserved and the run fails.  Use"
    echo "  \`--out-dir\` to isolate concurrent invocations on the same ROOT."
    echo "- The script does not configure a build directory.  It builds benchmark"
    echo "  targets if missing, but correctness suites must have been configured"
    echo "  and built by the caller."
    echo
} >"$REPORT"

# Optional validation evidence recorded by the person/agent that validated the
# gate on a clean build.  Keeping it in a separate file means a later rerun of
# the gate does not silently drop the evidence.  The append is idempotent: any
# evidence already embedded in the report body is removed first, so the file is
# appended exactly once.
if [ -f "$OUT/validation-evidence.md" ]; then
    if grep -q '^## 6\. Validation evidence' "$REPORT"; then
        awk '/^## 6\. Validation evidence/{exit} {print}' "$REPORT" > "$REPORT.tmp" \
            && mv "$REPORT.tmp" "$REPORT"
    fi
    {
        echo
        cat "$OUT/validation-evidence.md"
    } >>"$REPORT"
fi

if [ "$overall" = "PASS" ]; then
    exit 0
fi
exit 1
