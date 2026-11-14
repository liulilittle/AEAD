import io

p = 'docs/build/VERIFICATION_BUILD.md'
s = io.open(p, encoding='utf-8', newline='').read()

old = """Windows side: MSVC 19.51.36257 for x64, located through `vswhere` →
`C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat`.
No CMake is installed on the Windows side, so the MSVC build calls `cl.exe`
directly."""

new = """Windows side: `cl.exe` 19.44.35229 (toolset 14.44.35207) at
`C:\\Program Files\\Microsoft Visual Studio\\2022\\Enterprise\\VC\\Tools\\MSVC\\14.44.35207\\bin\\Hostx64\\x64\\cl.exe`,
driven through `vcvars64.bat`.  `scripts/build-msvc.ps1` locates that file by
trying `vswhere` first and then a list of known install roots (Enterprise,
Professional, Community, BuildTools) -- the exact path differs per machine, so
the script discovers it rather than hard-coding it.  No CMake is installed on
the Windows side, so the MSVC build calls `cl.exe` directly."""

if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('MSVC environment claim corrected')
else:
    print('PATTERN NOT FOUND -- dumping')
    i = s.find('Windows side')
    print(repr(s[i:i+320]))

