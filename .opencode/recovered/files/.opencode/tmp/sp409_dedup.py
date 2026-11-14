import io

# Deduplicate SP408 entries in plan.md and process.md (accidental double-run).
for path, marker in [('.opencode/plan.md', '- SP408：`aead_key_init_ex`'),
                     ('.opencode/process.md', '## SP408 — aead_key_init_ex')]:
    s = io.open(path, encoding='utf-8', newline='').read()
    first = s.find(marker)
    if first == -1:
        print('%s: marker not found' % path)
        continue
    second = s.find(marker, first + 1)
    if second == -1:
        print('%s: no duplicate' % path)
        continue
    # remove from second occurrence to end of that entry (next '\n- ' or '\n## ' or EOF)
    rest = s[second:]
    # find the end: next line starting with '- ' (plan) or '## ' (process)
    lines = rest.split('\n')
    keep = []
    removed = 0
    i = 0
    # skip the first line (the duplicate marker line)
    i = 1
    while i < len(lines):
        ln = lines[i]
        if ln.startswith('- ') or ln.startswith('## ') or ln.strip() == '':
            break
        i += 1
    removed_block = '\n'.join(lines[:i])
    remaining = '\n'.join(lines[i:])
    s2 = s[:second] + remaining
    io.open(path, 'w', encoding='utf-8', newline='').write(s2)
    print('%s: removed %d lines (duplicate SP408 block)' % (path, removed_block.count('\n') + 1))

