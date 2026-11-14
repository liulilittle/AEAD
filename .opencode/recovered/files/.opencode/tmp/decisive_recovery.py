import subprocess, os, glob, re
C = "/mnt/c/Users/liulilte"
TO = C + "/.local/share/opencode/tool-output"
GIT = C + "/AppData/Local/Temp/opencode/snap_frozen/8a98e6f421f27b1acaf924390f8ba9e532d62ebc"

def grep(args, timeout=90):
    try:
        r = subprocess.run(["grep"] + args, capture_output=True, timeout=timeout)
        return r.stdout.decode("utf-8", "replace")
    except Exception as e:
        return "ERR " + str(e)[:100]

print("NOW decisive recovery probe")
print()
print("===== A. grep 输出里 sve2_kernels.c.sp222-final 的行号（连续=全量源码, 跳跃=仅命中行）=====")
f1 = TO + "/tool_1c64e9a8e001PBnB1CYEQiGX5Z"
out = grep(["-a", "-m", "40", "sve2_kernels.c.sp222-final:", f1])
nums = [int(x) for x in re.findall(r"sp222-final:(\d+):", out)]
print("  line nums (first 40):", nums)
print("  min/max/count:", (min(nums), max(nums), len(nums)) if nums else "NONE")

print()
print("===== B. 这些 grep 输出是否含内核函数体（决定能否恢复实现）=====")
for s in ["svxar", "svld1", "svst1", "SVE_SIG0", "SVE_ROTR", r"w\[64\]", r"for \(i = 16", "svwhilelt", "uint32_t w"]:
    c = grep(["-a", "-c", "-E", s, f1]).strip()
    print("  %-22s = %s" % (s, c))

print()
print("===== C. 巨型 tool-output 头部（是否整文件 dump）=====")
files = sorted(glob.glob(TO + "/tool_*"), key=lambda p: os.path.getsize(p) if os.path.isfile(p) else 0, reverse=True)[:8]
for p in files:
    try:
        with open(p, "rb") as fh:
            h = fh.read(300)
        print("  %-42s %12d  %r" % (os.path.basename(p), os.path.getsize(p), h[:160]))
    except Exception as e:
        print("  ", os.path.basename(p), "read err", str(e)[:60])

print()
print("===== D. 命中记忆特征的 tool-output =====")
mem = [x for x in grep(["-r", "-l", "-E", "跨项目复用记忆|冻结需求|SP457", TO]).splitlines() if x.strip()]
for p in mem[:5]:
    try:
        with open(p, "rb") as fh:
            h = fh.read(300)
        print("  %-42s %12d  %r" % (os.path.basename(p), os.path.getsize(p), h[:160]))
    except Exception as e:
        print("  ", os.path.basename(p), "read err", str(e)[:60])

print()
print("===== E. snap_frozen git 仓库（GIT_DIR 正确打开，config 显示 worktree=F:/clua）=====")
env = dict(os.environ)
env["GIT_DIR"] = GIT
def git(args, timeout=40):
    try:
        r = subprocess.run(["git"] + args, capture_output=True, timeout=timeout, env=env)
        return (r.stdout + r.stderr).decode("utf-8", "replace")
    except Exception as e:
        return "ERR " + str(e)[:100]
print("  worktree from config: F:/clua  => 这是 clua 项目快照, 不是 AEAD")
print("  show-ref:", git(["show-ref"]).strip()[:300])
print("  log:", git(["log", "--oneline", "-5"]).strip()[:300])
print("  ls-tree HEAD:", git(["ls-tree", "HEAD"]).strip()[:300])
try:
    p = subprocess.run(["git", "cat-file", "--batch-all-objects", "--batch-check=%(objectname) %(objecttype)"],
                       capture_output=True, timeout=60, env=env)
    blobs = [l.split()[0] for l in p.stdout.decode("utf-8", "replace").splitlines() if l.endswith(" blob")]
    print("  total blobs:", len(blobs))
    hits = {"sve2": 0, "ranges": 0, "memory": 0, "sha256_impl": 0}
    for oid in blobs[:4000]:
        try:
            r = subprocess.run(["git", "cat-file", "blob", oid], capture_output=True, timeout=5, env=env)
            d = r.stdout
            if b"aead_arm_sve2_sha256" in d or b"sve2_kernels" in d: hits["sve2"] += 1
            if b"aead_ranges_overlap" in d: hits["ranges"] += 1
            if "跨项目复用记忆".encode() in d or b"R1 zero-dependency" in d: hits["memory"] += 1
            if b"svxar" in d or b"SVE_SIG0" in d: hits["sha256_impl"] += 1
        except Exception:
            pass
    print("  blob content hits (first 4000):", hits)
except Exception as e:
    print("  git blob scan error:", str(e)[:150])

print()
print("===== F. 判据 =====")
print("  B 全 0 + A 行号跳跃  => grep 输出只含命中行, 无法恢复完整 SVE2 内核实现")
print("  C 头部为 path:line: 文本  => 巨型文件也是 grep/read 输出而非源码归档")
print("  E worktree=F:/clua     => 快照仓库属异项目, 不含 AEAD")
print("DONE")

