import io
s = io.open('/mnt/f/AEAD/.opencode/tmp/sp279-selftest/gate.py', encoding='utf-8').read()
i = s.find('WHITELIST')
print(repr(s[i-20:i+120]))

