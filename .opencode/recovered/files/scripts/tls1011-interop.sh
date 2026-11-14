













BUILD=${1:-build-deliver}
DRV=/mnt/f/AEAD/$BUILD/tests/cxx/tls12_interop
[ -x "$DRV" ] || { echo "no driver $DRV"; exit 1; }
# A per-run work dir and a per-run port base.  The old fixed /tmp/t1011 plus
# `rm -rf` made two concurrent runs delete each other's logs: the symptom was a
# spurious "grep: ...srv.log: No such file or directory" and one FAIL cell,
# which looked like a protocol bug.  Scripts that own a fixed scratch path and
# a fixed port range cannot be run twice at once -- and "run it again to check"
# is exactly what a flaky-looking failure invites.
WORK=$(mktemp -d /tmp/t1011.XXXXXX)
# Stride 64 > the ~20 ports one run consumes, so concurrent runs cannot overlap.
PORT_BASE=$((24500 + ($$ % 24) * 64))
cd $WORK || exit 1
trap 'rm -rf "$WORK"' EXIT
