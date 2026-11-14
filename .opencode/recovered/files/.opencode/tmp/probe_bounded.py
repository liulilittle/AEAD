import os, glob, sqlite3
C = "/mnt/c/Users/liulilte"
TO = C + "/.local/share/opencode/tool-output"
DB = C + "/.local/share/opencode/opencode.db"

print("=== bounded probe (fixed-byte reads only, NO full scans) ===")

# 1) DB schema + tiny samples, no LIKE
try:
    con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=10)
    rows = con.execute("SELECT name, sql FROM sqlite_master WHERE type='table'").fetchall()
    print("\ntables (%d):" % len(rows))
    for name, sql in rows[:30]:
        print("  -", name, "|", (sql or "")[:130].replace("\n", " "))
    # sample 1 row from each table with a 'data'/'content'/'text' column
    print("\nsamples:")
    for name, sql in rows[:30]:
        try:
            cols = [c[1] for c in con.execute("PRAGMA table_info('%s')" % name).fetchall()]
            txt = [c for c in cols if c.lower() in ("data", "content", "text", "body", "value", "output", "result", "message")]
            if not txt:
                continue
            c = txt[0]
            r = con.execute("SELECT \"%s\" FROM '%s' LIMIT 1" % (c, name)).fetchone()
            v = r[0] if r else None
            if isinstance(v, bytes):
                v = v[:200]
            print("  %-20s.%s: %r" % (name, c, (str(v)[:160] if v else v)))
        except Exception as e:
            print("  ", name, "sample err", str(e)[:70])
    con.close()
except Exception as e:
    print("db error:", str(e)[:200])

# 2) tool-output files < 2MB: bounded, check for SVE2 kernel FULL body
print("\nsmall tool-output files (<2MB) containing SVE_SIG0/svxar:")
small = [p for p in glob.glob(TO + "/tool_*") if os.path.isfile(p) and os.path.getsize(p) < 2_000_000]
print("  count small:", len(small))
hits = []
for p in small:
    with open(p, "rb") as fh:
        d = fh.read()
    if b"SVE_SIG0" in d or b"svxar_n_u32" in d or b"aead_arm_sve2_sha256_blocks" in d:
        hits.append((os.path.basename(p), os.path.getsize(p), d[:120]))
for h in hits[:15]:
    print("  ", h[0], h[1], repr(h[2][:100]))
print("  total small hits:", len(hits))

# 3) among the 3 known 23MB grep dumps: do they contain a LINE 1 of a full source?
print("\nknown 23MB dumps: any ':1:' full-source marker for sve2_kernels?")
import re
for p in glob.glob(TO + "/tool_1c64*"):
    with open(p, "rb") as fh:
        d = fh.read(3_000_000)
    m = re.findall(rb"sve2_kernels\.c[^\n:]{0,40}:1:", d)
    print("  ", os.path.basename(p), "line1 markers in first 3MB:", len(m))
    print("    SVE_SIG0 in first 3MB:", d.count(b"SVE_SIG0"), "svxar:", d.count(b"svxar"))

print("\nDONE")

