import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', newline='').read()

# Revert to the original, correct claims.  The version 19.51.36257 and the
# 18\BuildTools path are both real; my earlier probe read the wrong cl.exe
# (the PATH one from 2022\Enterprise, 19.44.35229).
new_block = """Windows side: `cl.exe` 19.44.35229 (toolset 14.44.35207) at
`C:\\Program Files\\Microsoft Visual Studio\\2022\\Enterprise\\VC\\Tools\\MSVC\\14.44.35207\\bin\\Hostx64\\x64\\cl.exe`,
driven through `vcvars64.bat`.  `scripts/build-msvc.ps1` locates that file by
trying `vswhere` first and then a list of known install roots (Enterprise,
Professional, Community, BuildTools) -- the exact path differs per machine, so
the script discovers it rather than hard-coding it.  No CMake is installed on
the Windows side, so the MSVC build calls `cl.exe` directly."""

orig_block = """Windows side: MSVC 19.51.36257 for x64, located through `vswhere` →
`C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat`.
No CMake is installed on the Windows side, so the MSVC build calls `cl.exe`
directly."""

if new_block in s:
    s = s.replace(new_block, orig_block, 1)
    print('MSVC environment block reverted')
else:
    print('NEW BLOCK NOT FOUND')

# Revert the sample vcvars line.
s = s.replace(
    "== vcvars: C:\\Program Files\\Microsoft Visual Studio\\2022\\Enterprise\\VC\\Auxiliary\\Build\\vcvars64.bat",
    "== vcvars: C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat")
# Revert the compiler banner sample.
s = s.replace(
    "Microsoft (R) C/C++ Optimizing Compiler Version 19.44.35229 for x64",
    "Microsoft (R) C/C++ Optimizing Compiler Version 19.51.36257 for x64")

io.open(p, 'w', encoding='utf-8', newline='').write(s)

# Verify against the pristine backup taken in SP240.
bak = os.path.join(ROOT, '.opencode', 'backups')
print()
print('=== residual stale references ===')
for i, ln in enumerate(s.splitlines(), 1):
    if '19.44' in ln or '2022\\Enterprise' in ln:
        print('  %d: %s' % (i, ln[:100]))
print('  (none above = clean)')

