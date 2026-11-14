import io
aorig = io.open('/mnt/f/AEAD/scripts/check-doc-gates.sh', encoding='utf-8', newline='').read()
old = (
    'if [ "$fail" -ne 0 ]; then\n'
    '    printf \'\\nRESULT: FAIL -- at least one documentation/code gate failed\\n\'\n'
    '    exit 1\n'
    'fi\n'
)
cmut = aorig.replace(old, 'exit 0\n')
io.open('/mnt/f/AEAD/.opencode/tmp/cmut_check.sh', 'w', encoding='utf-8', newline='').write(cmut)
print('written')

