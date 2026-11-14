#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
python3 scripts/check-doc-api-comments.py 2>&1 | grep 'no header comment' -A 200 | grep 'in_docs=' | sort > /tmp/new.txt
cp .opencode/backups/check-doc-api-comments.py.20261108T1900Z /tmp/old_gate.py
python3 /tmp/old_gate.py 2>&1 | grep 'no header comment' -A 200 | grep 'in_docs=' | sort > /tmp/old.txt
echo "old lines: $(wc -l < /tmp/old.txt)  new lines: $(wc -l < /tmp/new.txt)"
diff /tmp/old.txt /tmp/new.txt && echo IDENTICAL

