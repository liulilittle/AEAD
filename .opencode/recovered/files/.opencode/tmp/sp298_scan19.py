#!/usr/bin/env python3
# SP298: the ./scripts/ occurrence is inside a Python string literal in
# VERIFICATION_BUILD.md: " 'cd /mnt/f/AEAD && ./scripts/build-all.sh'".
# The gate's strip_comments removes lines starting with '#' -- but this is a
# docstring content line, not a comment.  The regex should still match
# './scripts/build-all.sh'.  Why doesn't the gate see it?
# The gate's documented_invocations uses re.finditer over the WHOLE text with
# pattern r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)((?:[ \t]+[^\s#`]+)*)'.
# For './scripts/build-all.sh', '\b' before '\./' -- '.' is a non-word char,
# so \b requires a word char before it.  In "&& ./scripts/...", the char
# before '.' is a space -> \b fails!
# That is the defect: \b blocks the match when preceded by a non-word char.
import re
pat = re.compile(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)((?:[ \t]+[^\s#`]+)*)')
s = " 'cd /mnt/f/AEAD && ./scripts/build-all.sh'"
print('with \\b:', bool(pat.search(s)))
pat2 = re.compile(r'(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)((?:[ \t]+[^\s#`]+)*)')
print('without \\b:', bool(pat2.search(s)))

