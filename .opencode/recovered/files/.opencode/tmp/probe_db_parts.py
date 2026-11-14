import sqlite3, os
C = "/mnt/c/Users/liulilte"
DB = C + "/.local/share/opencode/opencode.db"
print("=== opencode.db part table: targeted full-text probes (no full scan) ===")
try:
    con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=15)
    # total parts
    n = con.execute("SELECT count(*) FROM part").fetchone()[0]
    print("part rows:", n)
    # schema
    print("part cols:", [c[1] for c in con.execute("PRAGMA table_info('part')").fetchall()])
    # targeted LIKE via index-free but bounded by early termination (EXISTS)
    syms = ["SVE_SIG0", "svxar_n_u32", "aead_arm_sve2_sha256_blocks", "sve2_kernels.c", "跨项目复用记忆", "SP241"]
    for s in syms:
        try:
            # LIMIT 1 makes it stop at first match; bounded
            r = con.execute("SELECT id, length(data) FROM part WHERE data LIKE ? LIMIT 3", ("%" + s + "%",)).fetchall()
            print("  %-32s hits(sample<=3)=%s" % (s, [(x[0][:16], x[1]) for x in r]))
        except Exception as e:
            print("  %-32s ERR %s" % (s, str(e)[:80]))
    # does any part hold a contiguous sve2_kernels.c body? sample a matched row
    r = con.execute("SELECT id, data FROM part WHERE data LIKE ? LIMIT 1", ("%aead_arm_sve2_sha256_blocks%",)).fetchone()
    if r:
        d = r[1] if isinstance(r[1], str) else r[1].decode("utf-8", "replace")
        print("\n  sample matched part id=%s len=%d" % (r[0], len(d)))
        print("  head:", repr(d[:400]))
        print("  SVE_SIG0 in this part:", d.count("SVE_SIG0"), " svxar:", d.count("svxar"), " line1:", d.count("sve2_kernels.c:1:"))
    # check if FTS table exists
    fts = con.execute("SELECT name FROM sqlite_master WHERE type='table' AND (name LIKE '%fts%' OR name LIKE '%search%')").fetchall()
    print("\n  FTS tables:", [x[0] for x in fts])
    con.close()
except Exception as e:
    print("db error:", str(e)[:200])
print("DONE")

