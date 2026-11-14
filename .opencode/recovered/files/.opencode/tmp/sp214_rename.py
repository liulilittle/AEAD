import io
p = 'scripts/verify-isa-flags.sh'
s = io.open(p, encoding='utf-8', newline='').read()
start = s.index('SHARED_SEEN=0')
marker = 'done <<< "${X86_OUT}"'
end = s.index(marker)
blk = s[start:end]
n = blk.count('"${flags}"')
blk2 = blk.replace('"${flags}"', '"${static_flags}"')
s = s[:start] + blk2 + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('replaced %d occurrences in the x86 block' % n)

