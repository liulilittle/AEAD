import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **The \"SIGHUP batch artifact\" was not inherent to qemu or parallel ctest "
    "— it was the background job never leaving the session.** Across repeated runs "
    "of the same tree the failing set changed every time and always clustered in "
    "the first ~8 tests, i.e. exactly when the next tool call landed. "
    "`nohup cmd &` only changes SIGHUP's default disposition; the job stays in the "
    "current WSL login session and gets SIGHUP when that session is torn down. "
    "Launching with `setsid nohup cmd < /dev/null > log 2>&1 &` gave **zero** "
    "SIGHUP over 2.5 minutes of the same call cadence (same tree, same -j8), "
    "where the previous runs produced 8-9 each time. Diagnostic rule: a failure "
    "set that drifts with launch timing is a launch artefact, not a defect; and "
    "\"it passes when run individually\" only proves it did not run at the moment "
    "the session died (SP229, D-478; supersedes the D-464 verdict).\n"
)

marker = "- **A Debug build can be red for three independent reasons"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')

