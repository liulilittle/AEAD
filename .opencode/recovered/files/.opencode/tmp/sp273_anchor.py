import io
s = io.open('/mnt/f/AEAD/scripts/check-doc-gates.sh', encoding='utf-8', newline='').read()
old = (
    'if [ "$fail" -ne 0 ]; then\n'
    '    printf \'\\nRESULT: FAIL -- at least one documentation/code gate failed\\n\'\n'
    '    exit 1\n'
    'fi\n'
)
print('contains old:', old in s)
print('count old:', s.count(old))
i = s.find('if [ "$fail"')
print(repr(s[i:i+160]))

