#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
python3 -c 'import ast,io; ast.parse(io.open("scripts/gen-kats.py",encoding="utf-8").read()); print("PY-SYNTAX-OK")'
echo "--- residual real /tmp references (excluding .opencode/tmp and the intentional /tmp/nowhere test strings):"
grep -rn '/tmp' scripts --include='*.sh' --include='*.py' \
  | grep -v '\.opencode/tmp' \
  | grep -v '/tmp/nowhere' \
  | grep -v '^\S*: *#' \
  || echo "  NONE"

