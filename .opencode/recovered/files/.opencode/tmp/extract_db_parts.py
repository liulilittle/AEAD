import sqlite3, os, json, re
C = "/mnt/c/Users/liulilte"
DB = C + "/.local/share/opencode/opencode.db"
OUT = "/mnt/f/AEAD/.opencode/tmp/recovered_parts"
os.makedirs(OUT, exist_ok=True)
con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=15)

def parts_for(sym, limit=12):
    return con.execute("SELECT id, length(data), data FROM part WHERE data LIKE ? LIMIT ?", ("%" + sym + "%", limit)).fetchall()

def dump(rows, label):
    print("\n===== %s =====" % label)
    for pid, ln, raw in rows:
        d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
        # is this a read tool result with full source?
        is_read = '"tool":"read"' in d or '"tool":"Read"' in d or '"type":"tool"' in d
        sig = d.count("SVE_SIG0") + d.count("svxar_n_u32") + d.count("svwhilelt")
        cat = "READ" if is_read else "other"
        print("  %-30s len=%-7s %-5s SVE_SIG0=%d svxar=%d svwhilelt=%d" %
              (pid[:28], ln, cat, d.count("SVE_SIG0"), d.count("svxar_n_u32"), d.count("svwhilelt")))
        # save each for later extraction
        with open(os.path.join(OUT, label.split()[0] + "_" + pid[:28] + ".txt"), "w", encoding="utf-8") as fh:
            fh.write(d)

for sym in ["SVE_SIG0", "svxar_n_u32", "跨项目复用记忆"]:
    dump(parts_for(sym), sym + " parts")

# Look specifically for a part that contains BOTH the kernel signature AND contiguous body lines
print("\n===== full-source candidates (contain svxar + SVE_SIG0 + >=50 lines) =====")
rows = con.execute("SELECT id, length(data), data FROM part WHERE data LIKE ? AND data LIKE ? LIMIT 20", ("%svxar_n_u32%", "%SVE_SIG0%")).fetchall()
for pid, ln, raw in rows:
    d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
    print("  %-30s len=%-7s lines=%d svxar=%d SIG0=%d" % (pid[:28], ln, d.count("\n"), d.count("svxar_n_u32"), d.count("SVE_SIG0")))
    with open(os.path.join(OUT, "kernel_" + pid[:28] + ".txt"), "w", encoding="utf-8") as fh:
        fh.write(d)

# memory full-file candidates
print("\n===== memory-file candidates (跨项目复用记忆, largest) =====")
rows = con.execute("SELECT id, length(data), data FROM part WHERE data LIKE ? ORDER BY length(data) DESC LIMIT 6", ("%跨项目复用记忆%",)).fetchall()
for pid, ln, raw in rows:
    d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
    print("  %-30s len=%-7s lines=%d R12=%d SP457=%d" % (pid[:28], ln, d.count("\n"), d.count("R12"), d.count("SP457")))
    with open(os.path.join(OUT, "memory_" + pid[:28] + ".txt"), "w", encoding="utf-8") as fh:
        fh.write(d)

con.close()
print("\nSaved to", OUT)
print("DONE")

