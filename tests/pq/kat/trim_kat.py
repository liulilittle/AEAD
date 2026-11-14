"""Trim the fetched KAT prefixes down to count = 0..9 (the range the test uses).

Run from tests/pq/kat after fetching the prefixes:
    python3 trim_kat.py

Keeps everything up to and including the `ss` line of count 9, so
gen_kat_header.py still parses the same ten vectors while the checked-in
files stay small.
"""
import glob

for path in sorted(glob.glob("h*.rsp")):
    keep = []
    with open(path) as f:
        for line in f:
            keep.append(line)
            stripped = line.strip()
            if stripped.startswith("count ="):
                if int(stripped.split("=", 1)[1]) > 9:
                    keep.pop()
                    break
            elif stripped.startswith("ss =") and len(keep) > 1:
                # `ss` closes a block; stop right after the tenth one.
                counts = sum(1 for l in keep if l.startswith("count ="))
                if counts == 10:
                    break
    with open(path, "w") as f:
        f.writelines(keep)
    print("%s: %d lines, %d bytes" % (path, len(keep),
                                      sum(len(l) for l in keep)))
