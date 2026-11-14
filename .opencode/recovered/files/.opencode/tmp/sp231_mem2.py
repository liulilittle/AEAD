import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Moving a script's scratch directory off WSL `/tmp` can break it: the repo "
    "lives on `/mnt/f` (Windows NTFS via 9p/drvfs), which does not support "
    "`mkfifo`.** `tls1011-extra-interop.sh` failed at its renegotiation section with "
    "`mkfifo: cannot create fifo 'renA-10.fifo': Operation not supported` after the "
    "SP227 cleanup moved its work dir to `$ROOT/.opencode/tmp`. Replaced all three "
    "FIFOs with anonymous pipes (`{ writer; } | run_pty ...` and "
    "`openssl s_server ... < <( sleep 2.0; printf 'r\\n'; sleep 15 ) &`), which give "
    "the same \"stdin is not at EOF yet\" property without needing filesystem "
    "support; the script then passed 13/13 including 2A/2B/2C renegotiation. Before "
    "relocating a scratch dir, check for mkfifo/Unix-socket/hard-link usage, and "
    "remember `bash -n` cannot see filesystem-level failures — only an end-to-end "
    "run does (SP231, D-480).\n"
    "- **The install-and-consume gate and its negative controls hold up end to end.** "
    "`install-consume.sh` passes (config + version files present, 42/42 public "
    "headers installed, downstream consumer builds and passes 2/2), and "
    "`install-consume-selftest.sh` reports 7 as-expected / 0 unexpected — each of the "
    "five historical install defects (missing aeadConfig.cmake, version mismatch, "
    "wrong exported target name, empty VERSION, missing headers) makes the gate fail, "
    "and restoring the tree makes it pass again. `thread-safety.sh` passes with "
    "`halt_on_error=1` (4/4, 1001 instrumentation points, no races) and "
    "`tls1011-interop.sh` gives 16/16 against OpenSSL 3.0.13 (SP231).\n"
)

marker = "- **Every ctest invocation overwrites"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')

