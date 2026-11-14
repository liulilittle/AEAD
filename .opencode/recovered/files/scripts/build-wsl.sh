




























ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

MODE="release"
ARCH="native"
COMPILER="gcc"
SANITIZE=0
CLEAN=0
JOBS=""
NO_TESTS=0

usage() {
    sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        debug|release)   MODE="$1" ;;
        native|aarch64)  ARCH="$1" ;;
        --sanitize)      SANITIZE=1 ;;
        --no-tests)      NO_TESTS=1 ;;
        --clean)         CLEAN=1 ;;
        --compiler)      shift; COMPILER="${1:-}" ;;
        --compiler=*)    COMPILER="${1#*=}" ;;
        --jobs)          shift; JOBS="${1:-}" ;;
        --jobs=*)        JOBS="${1#*=}" ;;
        -h|--help)       usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 1 ;;
    esac
    shift
done

case "${MODE}" in debug|release) ;; *) echo "error: bad mode '${MODE}'" >&2; exit 2 ;; esac
case "${ARCH}" in native|aarch64) ;; *) echo "error: bad arch '${ARCH}'" >&2; exit 2 ;; esac
case "${COMPILER}" in gcc|clang) ;; *) echo "error: bad compiler '${COMPILER}'" >&2; exit 2 ;; esac

BUILD_DIR_NAME="wsl-${MODE}-${ARCH}"
if [ "${COMPILER}" = "clang" ]; then
    BUILD_DIR_NAME="${BUILD_DIR_NAME}-clang"
fi
if [ "${SANITIZE}" -eq 1 ]; then
    BUILD_DIR_NAME="${BUILD_DIR_NAME}-san"
