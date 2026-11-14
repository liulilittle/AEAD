import io, os, re, sys
ROOT = '/mnt/f/AEAD'
sys.path.insert(0, os.path.join(ROOT, '.opencode/tmp'))
# import the gate's dispatcher by reading it
src = io.open(os.path.join(ROOT, 'scripts/check-doc-args.py'), encoding='utf-8').read()
src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % os.path.join(ROOT, '.opencode/tmp/doc-args-fixture'))
ns = {}
exec(compile(src, 'gate', 'exec'), ns)
disp = ns['dispatcher'](os.path.join(ROOT, '.opencode/tmp/doc-args-fixture/scripts/demo.sh'))
print('disp:', disp)
print()
print('arg_accepted("clang"):', ns['arg_accepted']('clang', disp, None))
print('arg_accepted("--compiler"):', ns['arg_accepted']('--compiler', disp, None))
print('arg_accepted("--bogus-flag"):', ns['arg_accepted']('--bogus-flag', disp, None))

