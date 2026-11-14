import os
R = "/mnt/f/AEAD/.opencode/tmp/recovered_full"

def read(name):
    p = os.path.join(R, name)
    with open(p, "r", encoding="utf-8") as fh:
        return fh.read()

s = read("sve2_kernels.c")
print("=== sve2_kernels.c recovered: %d bytes, %d lines ===" % (len(s), s.count("\n")))
print("aead_arm_sve2_sha256_blocks occurrences:", s.count("aead_arm_sve2_sha256_blocks"))
for kw in ["svxar_n_u32", "SVE_SIG0", "SVE_ROTR32", "svwhilelt", "svld1", "svst1"]:
    print("  %-14s = %d" % (kw, s.count(kw)))
verbatim = "svxar_n_u32((x), SVE_ROTR32(pg, (x), 11), 7)"
print("\nrun_sp241_checks.sh mutation string EXACT match:", verbatim in s)
# show actual svxar lines
print("\nactual svxar lines in recovered kernel:")
for i, ln in enumerate(s.split("\n"), 1):
    if "svxar" in ln or "SVE_SIG0" in ln or "SVE_ROTR32" in ln:
        print("  %d: %s" % (i, ln.strip()[:160]))

for name in ["memory.md", "plan.md", "process.md", "discover.md"]:
    txt = read(name)
    nonempty = sum(1 for ln in txt.split("\n") if ln.strip())
    print("\n=== %s: %d bytes, %d lines, %d non-empty ===" % (name, len(txt), txt.count("\n"), nonempty))
    heads = [ln for ln in txt.split("\n") if ln.startswith("#") or ln.startswith("## ")]
    print("  headings (%d):" % len(heads))
    for h in heads[:12]:
        print("    ", h[:100])
print("\nDONE")

