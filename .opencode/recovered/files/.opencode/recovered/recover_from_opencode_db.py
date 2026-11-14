#!/usr/bin/env python3
"""recover_from_opencode_db.py -- best-effort restore of F:\\AEAD files that were
read/written through opencode tools. The 6.8GB opencode.db `part` table stores
every historical tool result; a 2026-11-11 tree wipe deleted the working tree,
but read/write shards survive here.

For each file: prefer the LATEST full `write` snapshot (input.content); otherwise
merge all `read` shards by line number (longest text wins on conflict). Output is
a best-effort reconstruction with explicit per-file coverage in MANIFEST.tsv;
blank lines mark unrecovered regions. This is REFERENCE/EVIDENCE, NOT a
compilable tree -- full restoration still needs the user's VCS/backup.

Stdlib only. Read-only against db (immutable), writes only under
F:\\AEAD\\.opencode\\recovered\\.
"""
import sqlite3, os, json, re, time

C = "/mnt/c/Users/liulilte"
DB = C + "/.local/share/opencode/opencode.db"
OUT = "/mnt/f/AEAD/.opencode/recovered"
FILES = os.path.join(OUT, "files")
os.makedirs(FILES, exist_ok=True)
BUDGET = 240

def norm(fp):
    return (fp or "").replace("/", "\\").lower()

def numbered_lines(out):
    """Extract (lineno, text) from a read-tool <content> 'NNN: text' block."""
    res = []
    m = re.search(r"<content>(.*?)(?:</content>|$)", out, re.S)
    body = m.group(1) if m else ""
    for ln in body.split("\n"):
        mm = re.match(r"^(\d+): ?(.*)$", ln)
        if mm:
            res.append((int(mm.group(1)), mm.group(2)))
    return res

# file -> {"lines": {n: text}, "write": (time_created, [lines]), "parts": int}
data = {}
t0 = time.time()
con = sqlite3.connect("file:%s?mode=ro&immutable=1" % DB, uri=True, timeout=15)
cur = con.execute("SELECT id, data, time_created FROM part WHERE data LIKE '%AEAD%'")
scanned = 0
for pid, raw, tc in cur:
    if time.time() - t0 > BUDGET:
        print("!! time budget at", scanned, "parts")
        break
    scanned += 1
    d = raw if isinstance(raw, str) else raw.decode("utf-8", "replace")
    try:
        obj = json.loads(d)
    except Exception:
        continue
    if obj.get("type") != "tool":
        continue
    tool = obj.get("tool", "")
    st = obj.get("state", {}) or {}
    inp = st.get("input", {}) or {}
    fp = norm(inp.get("filePath"))
    if not fp.startswith("f:\\aead") and not fp.startswith("/mnt/f/aead"):
        continue
    out = st.get("output", "") or ""
    rec = data.setdefault(fp, {"lines": {}, "write": None, "parts": 0, "reads": 0, "writes": 0})
    rec["parts"] += 1
    if tool == "read":
        for n, t in numbered_lines(out):
            if n not in rec["lines"] or len(t) > len(rec["lines"][n]):
                rec["lines"][n] = t
        rec["reads"] += 1
    elif tool == "write":
        content = inp.get("content", "")
        if content:
            snap = content.split("\n")
            if rec["write"] is None or (tc or 0) >= rec["write"][0]:
                rec["write"] = (tc or 0, snap)
            rec["writes"] += 1
con.close()
print("scanned_parts=%d  elapsed=%.1fs  distinct_files=%d" % (scanned, time.time()-t0, len(data)))

manifest = []
for fp, rec in sorted(data.items()):
    # base = latest full write snapshot, else read merge
    if rec["write"] is not None:
        snap = rec["write"][1]
        lines = {i: t for i, t in enumerate(snap, 1)}
        for n, t in rec["lines"].items():   # reads overlay (may be later version)
            lines[n] = t
        src = "write+read"
    else:
        lines = rec["lines"]
        src = "read"
    if not lines:
        continue
    mx = max(lines)
    missing = sum(1 for n in range(1, mx+1) if n not in lines)
    nonempty = sum(1 for n in range(1, mx+1) if lines.get(n, "").strip())
    cover = 100.0 * (mx - missing) / mx
    # safe output path: strip drive prefix, keep rest
    rel = fp.replace("f:\\aead\\", "").replace("f:\\aead", "").replace("\\", "/")
    rel = rel.lstrip("/") or "_root"
    dst = os.path.join(FILES, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", encoding="utf-8", newline="\n") as fh:
        for n in range(1, mx+1):
            fh.write(lines.get(n, "") + "\n")
    manifest.append((rel, mx, missing, cover, nonempty, src, rec["reads"], rec["writes"]))

mp = os.path.join(OUT, "MANIFEST.tsv")
with open(mp, "w", encoding="utf-8") as fh:
    fh.write("path\tmaxline\tmissing\tcover%\tnonempty\tsource\treads\twrites\n")
    for rel, mx, missing, cover, ne, src, r, w in sorted(manifest, key=lambda x: -x[3]):
        fh.write("%s\t%d\t%d\t%.1f\t%d\t%s\t%d\t%d\n" % (rel, mx, missing, cover, ne, src, r, w))

print("recovered_files=%d -> %s" % (len(manifest), OUT))
print("\nTop 15 by coverage:")
for rel, mx, missing, cover, ne, src, r, w in sorted(manifest, key=lambda x: -x[3])[:15]:
    print("  %6.1f%%  %4d/%4d  %-8s  %s" % (cover, mx-missing, mx, src, rel[:60]))
print("\nFull-coverage (100%%) files:", sum(1 for m in manifest if m[3] >= 99.9))
print("Files >=90%%:", sum(1 for m in manifest if m[3] >= 90))
print("DONE")

