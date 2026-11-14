import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, '.opencode', 'memory.md')
s = io.open(p, encoding='utf-8', newline='').read()

i = s.find("**A documented environment claim is a snapshot")
j = s.find("\n- **", i + 1)
old = s[i:j]
new = ("**When auditing a documented toolchain, reproduce the script's own selection logic — "
       "`command -v <tool>` compares against the wrong install.** I reported "
       "`VERIFICATION_BUILD.md`'s MSVC claim as stale (19.51.36257 at "
       "`...\\18\\BuildTools\\...`) after reading the version from the `cl.exe` on `PATH`, which "
       "was 19.44.35229 from `2022\\Enterprise`. Both installs exist on this machine; "
       "`vswhere -latest` selects `18\\BuildTools`, whose cl.exe **is** 19.51.36257, and the "
       "documented vcvars path exists. The doc was correct and my edit was reverted. Rule: if a "
       "script locates its toolchain via `vswhere`/a candidate list, audit the claim by running "
       "that same selection, not by resolving the tool name; and before reporting a mismatch, "
       "confirm both sides are the same install (SP241, D-496).")
s = s[:i] + new + s[j:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory bullet corrected')
print()
print('=== verify ===')
print(new[:180])

