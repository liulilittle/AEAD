import io, os, sys
ROOT = '/mnt/f/AEAD'
src = io.open(os.path.join(ROOT, 'scripts/check-doc-values.py'), encoding='utf-8').read()
src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % os.path.join(ROOT, '.opencode/tmp/doc-values-fixture'))
ns = {}
exec(compile(src, 'gate', 'exec'), ns)
for rel, script, args in ns['documented_invocations']():
    print(rel, script, args)
    vals = ns['value_validations'](os.path.join(ROOT, '.opencode/tmp/doc-values-fixture', script))
    print('  validators:', vals)
    print('  value_ok("bogus"):', ns['value_ok']('bogus', vals.get('--compiler')))

