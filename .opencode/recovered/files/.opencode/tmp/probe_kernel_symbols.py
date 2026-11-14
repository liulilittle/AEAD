import subprocess, os, glob, re, sqlite3
C = "/mnt/c/Users/liulilte"
TO = C + "/.local/share/opencode/tool-output"
DB = C + "/.local/share/opencode/opencode.db"

print("=== PHASE 3: search kernel-UNIQUE symbols across ALL tool-output + db ===\n")

# 1) grep -l stops at first match per file => bounded even on GB files
SYMS = ["SVE_SIG0", "svxar_n_u32", "svwhilelt_b32", "aead_arm_sve2_sha256_blocks"]
allfiles = glob.glob(TO + "/tool_*")
print("tool-output files:", len(allfiles))
for sym in SYMS:
    try:
        r = subprocess.run(["grep", "-r", "-l", "-F", sym, TO], capture_output=True, timeout=180)
        hits = [x for x in r.stdout.decode("utf-8", "replace").splitlines() if x.strip()]
        print("  %-30s files=%d" % (sym, len(hits)))
        for h in hits[:8]:
            print("      ", os.path.basename(h), os.path.getsize(h))
    except subprocess.TimeoutExpired:
        print("  %-30s TIMEOUT" % sym)
    except Exception as e:
        print("  %-30s ERR %s" % (sym, str(e)[:80]))

print("\n=== 2) if any hit, does it hold a CONTIGUOUS full source? ===")
try:
    r = subprocess.run(["grep", "-r", "-l", "-F", "SVE_SIG0", TO], capture_output=True, timeout=180)
    hits = [x for x in r.stdout.decode("utf-8", "replace").splitlines() if x.strip()]
except Exception:
    hits = []
for p in hits[:4]:
    with open(p, "rb") as fh:
        head = fh.read(200)
    print("  %s size=%d head=%r" % (os.path.basename(p), os.path.getsize(p), head[:120]))
    # look for sve2_kernels.c:1: style full dump
    try:
        g = subprocess.run(["grep", "-a", "-m", "5", "-E", "sve2_kernels\\.c[^:]*:1:", p], capture_output=True, timeout=30)
        print("    line-1 markers:", g.stdout.decode("utf-8", "replace")[:200].strip() or "NONE")
    except Exception as e:
        print("    err", str(e)[:60])

print("\n=== 3) opencode.db (sqlite readonly immutable) ===")
try:
    con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=10)
    rows = con.execute("SELECT name FROM sqlite_master WHERE type='table'").fetchall()
    tables = [r[0] for r in rows]
    print("  tables:", tables[:40])
    for t in tables:
        try:
            cols = [c[1] for c in con.execute("PRAGMA table_info('%s')" % t).fetchall()]
            # find text-ish columns
            txt = [c for c in cols if c.lower() in ("data", "content", "text", "body", "value", "part", "message", "output", "result")]
            if not txt:
                continue
            n = con.execute("SELECT count(*) FROM '%s'" % t).fetchone()[0]
            found = {}
            for c in txt[:3]:
                for sym in ["SVE_SIG0", "aead_arm_sve2_sha256_blocks", "svxar_n_u32"]:
                    try:
                        q = "SELECT count(*) FROM '%s' WHERE \"%s\" LIKE ?" % (t, c)
                        k = con.execute(q, ("%" + sym + "%",)).fetchone()[0]
                        if k:
                            found[(c, sym)] = k
                    except Exception:
                        pass
            print("  table %-20s rows=%-8s cols=%s hits=%s" % (t, n, cols[:8], found))
        except Exception as e:
            print("  table", t, "err", str(e)[:80])
    con.close()
except Exception as e:
    print("  db open error:", str(e)[:200])

print("\nDONE")

