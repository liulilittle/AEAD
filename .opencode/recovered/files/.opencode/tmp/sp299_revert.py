#!/usr/bin/env python3
# SP299: all negation bodies are ''|*[!0-9]*) -- vals ends up EMPTY either
# way, so the negation flag is dead code.  The REAL fix that matters is the
# numeric-guard precedence (MUTANT B, killed).  The negation change is
# harmless but untestable -- revert it to keep the diff minimal (SP292 lesson:
# don't add unverifiable code).
import io, os
p = '/mnt/f/AEAD/scripts/check-doc-values.py'
s = io.open(p, encoding='utf-8', newline='').read()
old = """        cm = re.search(r'case\\s+"\\$\\{?%s\\}?"\\s+in(.*?)esac' % re.escape(var), txt, re.S)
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
new = """        cm = re.search(r'case\\s+"\\$\\{?%s\\}?"\\s+in(.*?)esac' % re.escape(var), txt, re.S)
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
assert old in s, 'negation block not found'
s = s.replace(old, new)
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('reverted negation change')

