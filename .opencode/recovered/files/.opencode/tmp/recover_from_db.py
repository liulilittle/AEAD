import sqlite3, os, json, re, time

C = "/mnt/c/Users/liulilte"
DB = C + "/.local/share/opencode/opencode.db"
STAGE = "/mnt/f/AEAD/.opencode/tmp/recovered_full"
os.makedirs(STAGE, exist_ok=True)

TARGETS = [
    ("f:\\aead\\.opencode\\memory.md",   "memory.md",   2086),
    ("f:\\aead\\.opencode\\plan.md",     "plan.md",     1049),
    ("f:\\aead\\.opencode\\process.md",  "process.md",  3318),
    ("f:\\aead\\.opencode\\discover.md", "discover.md", 4299),
    ("f:\\aead\\src\\arm\\sve2_kernels.c", "sve2_kernels.c", 469),
]

def parse_content(out):
    """Extract {lineno: text} from a read-tool <content> block."""
    lines = {}
    m = re.search(r"<content>(.*?)</content>", out, re.S)
    if not m:
        # maybe no closing tag (truncated output)
        m = re.search(r"<content>(.*)", out, re.S)
    if not m:
        return lines
    body = m.group(1)
    for ln in body.split("\n"):
        mm = re.match(r"^(\d+): (.*)$", ln)
        if mm:
            lines[int(mm.group(1))] = mm.group(2)
    return lines

con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=15)
# gather all read parts once, group by normalized path
buckets = {t[0]: {} for t in TARGETS}
parts_used = {t[0]: 0 for t in TARGETS}
t0 = time.time()
cur = con.execute('SELECT id, data FROM part WHERE data LIKE \'%"tool":"read"%\'')
for pid, raw in cur:
    if time.time() - t0 > 200:
        print("!! time budget"); break
    d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
    if "AEAD" not in d:
        continue
    try:
        obj = json.loads(d)
    except Exception:
        continue
    st = obj.get("state", {})
    inp = st.get("input", {}) or {}
    fp = (inp.get("filePath", "") or "").replace("/", "\\").lower()
    if fp not in buckets:
        continue
    out = st.get("output", "") or ""
    got = parse_content(out)
    if not got:
        continue
    parts_used[fp] += 1
    # merge: prefer non-truncated (longer) value on conflict
    for n, txt in got.items():
        if n not in buckets[fp] or len(txt) >= len(buckets[fp][n]):
            buckets[fp][n] = txt
con.close()

print("elapsed=%.1fs" % (time.time() - t0))
print()
for fp, outname, expected in TARGETS:
    lines = buckets[fp]
    mx = max(lines) if lines else 0
    missing = [n for n in range(1, mx + 1) if n not in lines]
    # write file: 1..mx, blanks for missing
    dst = os.path.join(STAGE, outname)
    with open(dst, "w", encoding="utf-8", newline="\n") as fh:
        for n in range(1, mx + 1):
            fh.write(lines.get(n, "") + "\n")
    size = os.path.getsize(dst)
    print("=== %s ===" % outname)
    print("  parts_used=%d  maxline=%d  expected=%d  missing=%d  coverage=%.1f%%" %
          (parts_used[fp], mx, expected, len(missing), 100.0 * (mx - len(missing)) / max(mx, 1)))
    if missing[:20]:
        print("  first missing lines:", missing[:20])
    # marker checks
    full = "\n".join(lines.get(n, "") for n in range(1, mx + 1))
    print("  markers: aead_arm_sve2_sha256_blocks=%d  svxar=%d  SVE_SIG0=%d  跨项目复用记忆=%d  SP240=%d" %
          (full.count("aead_arm_sve2_sha256_blocks"), full.count("svxar"), full.count("SVE_SIG0"),
           full.count("跨项目复用记忆"), full.count("SP240")))
    print("  staged -> %s (%d bytes)" % (dst, size))
print()
print("DONE")

