#!/usr/bin/env python3
# SP299: restore the negation-pattern recognition (the revert was wrong).
import io
p = '/mnt/f/AEAD/scripts/check-doc-values.py'
s = io.open(p, encoding='utf-8', newline='').read()
old = """        cm = re.search(r'case\\s+"\\$\\{?%s\\}?"\\s+in(.*?)esac' % re.escape(var), txt, re.S)
        if cm:
            vals = set()
            for line in cm.group(1).split('\\n'):
                s = line.strip()
                vm = re.match(r'^([^)]+)\\)', s)
                if not vm:
                    continue
                for tok in vm.group(1).split('|'):
                    tok = tok.strip()
                    if tok and tok != '*' and not tok.startswith('*'):
                        vals.add(tok)
            if vals:
                validators[flag] = ('enum', vals)
                continue"""
new = """        cm = re.search(r'case\\s+"\\$\\{?%s\\}?"\\s+in(.*?)esac' % re.escape(var), txt, re.S)
        if cm:
            vals = set()
            negation = False
            for line in cm.group(1).split('\\n'):
                s = line.strip()
                vm = re.match(r'^([^)]+)\\)', s)
                if not vm:
                    continue
                for tok in vm.group(1).split('|'):
                    tok = tok.strip()
                    if tok == '' or tok == '*' or tok.startswith('*'):
                        continue
                    if tok == "''" or tok.startswith('!') or tok.startswith('[!'):
                        negation = True
                        continue
                    vals.add(tok)
            if vals and not negation:
                validators[flag] = ('enum', vals)
                continue"""
assert old in s, 'block not found'
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('restored negation recognition')

