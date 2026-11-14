import sqlite3, os, json, re, time
C = "/mnt/c/Users/liulilte"
DB = C + "/.local/share/opencode/opencode.db"
t0 = time.time()
BUDGET = 240  # seconds

# collect read-tool parts for F:\AEAD files
reads = {}   # normpath -> list of (offset, maxline, nlines, pid)
nparts = 0
con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=15)
try:
    cur = con.execute('SELECT id, data FROM part WHERE data LIKE \'%"tool":"read"%\'')
    for pid, raw in cur:
        if time.time() - t0 > BUDGET:
            print("!! TIME BUDGET hit at", nparts, "parts")
            break
        nparts += 1
        d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
        if "F:\\\\AEAD" not in d and "F:\\AEAD" not in d:
            continue
        try:
            obj = json.loads(d)
        except Exception:
            continue
        st = obj.get("state", {})
        inp = st.get("input", {}) or {}
        fp = inp.get("filePath", "")
        if "AEAD" not in fp:
            continue
        out = st.get("output", "") or ""
        # normalize path
        norm = fp.replace("/", "\\").lower()
        off = inp.get("offset", 0) or 0
        # extract line numbers from <content> NNN:
        nums = [int(x) for x in re.findall(r"(?m)^(\d+): ", out)]
        maxline = max(nums) if nums else 0
        minline = min(nums) if nums else 0
        reads.setdefault(norm, []).append((off, minline, maxline, len(nums), pid))
except Exception as e:
    print("stream error:", str(e)[:150])
finally:
    con.close()

print("elapsed=%.1fs  read-parts-scanned=%d  distinct-AEAD-files-with-reads=%d" % (time.time()-t0, nparts, len(reads)))
print()
print("===== sve2_kernels.c shards =====")
for k, v in reads.items():
    if "sve2_kernels.c" in k:
        print("  path:", k)
        for off, mn, mx, nl, pid in sorted(v):
            print("    offset=%-5s lines %s..%s (n=%d) pid=%s" % (off, mn, mx, nl, pid[:20]))
print()
print("===== four memory files (any .md with 记忆/plan/process/discover) =====")
for k, v in reads.items():
    if k.endswith(("memory.md", "plan.md", "process.md", "discover.md")) and "opencode" in k:
        mxs = [x[2] for x in v]
        print("  %-45s parts=%d maxline=%s" % (k[-45:], len(v), max(mxs) if mxs else 0))
print()
print("===== top 40 distinct AEAD files by read coverage =====")
items = sorted(reads.items(), key=lambda kv: max((x[2] for x in kv[1]), default=0), reverse=True)
for k, v in items[:40]:
    print("  maxline=%-6s parts=%-3d %s" % (max((x[2] for x in v), default=0), len(v), k[-80:]))
print()
print("===== SUMMARY =====")
# categorize
cats = {"src/": 0, "tests/": 0, "include/": 0, "scripts/": 0, ".opencode/": 0, "root": 0, "other": 0}
for k in reads:
    if "\\src\\" in k: cats["src/"] += 1
    elif "\\tests\\" in k: cats["tests/"] += 1
    elif "\\include\\" in k: cats["include/"] += 1
    elif "\\scripts\\" in k: cats["scripts/"] += 1
    elif "\\.opencode\\" in k: cats[".opencode/"] += 1
    elif k.count("\\") <= 1: cats["root"] += 1
    else: cats["other"] += 1
print("  distinct files with >=1 read, by area:", cats)
print("  TOTAL distinct files recoverable (at least partially):", len(reads))
print("  (whole library was ~5992 files; db holds only files/offsets that were READ)")
print("DONE")

