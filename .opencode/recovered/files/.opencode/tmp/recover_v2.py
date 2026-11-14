import sqlite3, os, json, re, time

C = "/mnt/c/Users/liulilte"
DB = C + "/.local/share/opencode/opencode.db"
STAGE = "/mnt/f/AEAD/.opencode/tmp/recovered_full"
os.makedirs(STAGE, exist_ok=True)

TARGETS = [
    ("f:\\aead\\.opencode\\memory.md", "memory.md", 2086),
    ("f:\\aead\\.opencode\\plan.md", "plan.md", 1049),
    ("f:\\aead\\.opencode\\process.md", "process.md", 3318),
    ("f:\\aead\\.opencode\\discover.md", "discover.md", 4299),
    ("f:\\aead\\src\\arm\\sve2_kernels.c", "sve2_kernels.c", 469),
]
lookup = {t[0]: {} for t in TARGETS}
stats = {t[0]: {"read": 0, "write_full": 0, "edit": 0, "bash_lines": 0} for t in TARGETS}

def norm(fp):
    return (fp or "").replace("/", "\\").lower()

def which_target(d):
    # match against exact target path strings as they appear in JSON (escaped backslashes)
    low = d.lower()
    for fp, _, _ in TARGETS:
        variants = [fp, fp.replace("\\", "\\\\"), fp.replace("\\", "/")]
        if any(v in low for v in variants):
            return fp
    return None

def put(fp, n, txt, kind):
    if not (1 <= n <= 10000):
        return
    cur = lookup[fp].get(n)
    # prefer longer (less truncated); write-full wins ties by arriving first
    if cur is None or len(txt) > len(cur[0]):
        lookup[fp][n] = (txt, kind)
        stats[fp][kind] = stats[fp].get(kind, 0) + 1

def parse_numbered(out):
    """read-tool <content> style: 'NNN: text' lines."""
    res = []
    m = re.search(r"<content>(.*?)(?:</content>|$)", out, re.S)
    body = m.group(1) if m else ""
    for ln in body.split("\n"):
        mm = re.match(r"^(\d+): (.*)$", ln)
        if mm:
            res.append((int(mm.group(1)), mm.group(2)))
    return res

con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=15)
t0 = time.time()
BUDGET = 220
cur = con.execute("SELECT id, data FROM part WHERE data LIKE '%AEAD%'")
for pid, raw in cur:
    if time.time() - t0 > BUDGET:
        print("!! time budget"); break
    d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
    fp = which_target(d)
    if not fp:
        continue
    try:
        obj = json.loads(d)
    except Exception:
        continue
    st = obj.get("state", {}) or {}
    inp = st.get("input", {}) or {}
    out = st.get("output", "") or ""
    tool = obj.get("tool", "")

    if tool == "read" and norm(inp.get("filePath")) == fp:
        for n, t in parse_numbered(out):
            put(fp, n, t, "read")
    elif tool == "write" and norm(inp.get("filePath")) == fp:
        content = inp.get("content", "")
        if content:
            for i, ln in enumerate(content.split("\n"), 1):
                put(fp, i, ln, "write_full")
            stats[fp]["write_full"] += 1
    elif tool == "edit" and norm(inp.get("filePath")) == fp:
        # newString appended as candidate lines (positional fill only when gaps)
        stats[fp]["edit"] += 1
    else:
        # bash output: grep -n style 'NNN:text' or 'NNN: text' with path context
        if "sve2_kernels" in fp:
            for n, t in parse_numbered(out):
                put(fp, n, t, "bash_lines")

con.close()
print("elapsed=%.1fs" % (time.time() - t0))
print()
for fp, outname, expected in TARGETS:
    lines = lookup[fp]
    mx = max(lines) if lines else 0
    missing = [n for n in range(1, mx + 1) if n not in lines]
    dst = os.path.join(STAGE, outname)
    with open(dst, "w", encoding="utf-8", newline="\n") as fh:
        for n in range(1, mx + 1):
            v = lines.get(n)
            fh.write((v[0] if v else "") + "\n")
    print("=== %-18s maxline=%d expected=%d missing=%d cover=%.1f%% stats=%s" %
          (outname, mx, expected, len(missing), 100.0*(mx-len(missing))/max(mx,1), stats[fp]))
print()
print("DONE")

