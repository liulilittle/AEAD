












# Usage:
#   scripts/oracle-diff.sh --candidate ./build/my_cli
#   scripts/oracle-diff.sh --algo aes-128-gcm --count 2000 --seed 1 \
#                          --candidate ./build/my_cli --stop-on-first
#   scripts/oracle-diff.sh --count 500 --candidate ./build/my_cli --jobs 4
#
# Exit: 0 = all compared lines match, 1 = mismatch or failure, 2 = usage.
set -u

CANDIDATE=""
