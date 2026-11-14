#!/usr/bin/env python3
# SP280: check WHITELIST reasons are non-empty.
import ast, io
src = io.open('/mnt/f/AEAD/scripts/check-doc-macro-usage.py', encoding='utf-8').read()
tree = ast.parse(src)
for node in ast.walk(tree):
    if isinstance(node, ast.Assign) and getattr(node.targets[0], 'id', '') == 'WHITELIST':
        empties = [k.value for k, v in zip(node.value.keys, node.value.values)
                   if isinstance(v, ast.Constant) and not v.value]
        print('WHITELIST entries:', len(node.value.keys))
        print('empty reasons:', empties)

