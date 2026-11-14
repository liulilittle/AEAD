import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Every ctest invocation overwrites `Testing/Temporary/LastTest.log` — "
    "`ctest -N`, `ctest -R <one test>` and `--rerun-failed` all leave only the "
    "LAST call behind.** Writing a tree-coverage gate showed a fixture whose log "
    "clearly contained `1/1 Test: t1 ... Passed` being reported as never-run; "
    "inspecting it revealed an empty `Start/End testing` wrapper timestamped at "
    "the gate's own run. The same mechanism explains several trees' LastTest "
    "logs all showing the same minute with zero records — my own enumeration "
    "scripts ran `ctest -N` in every tree. Any \"has this tree been run?\" check "
    "must back up and restore the log around its own ctest calls, and must "
    "distinguish GAP (0 records) from PARTIAL (some) from OK (all); the log line "
    "shape is `N/M Test: <name>`, not the console's `Test #N:` (SP230, D-479).\n"
    "- **`scripts/check-tree-coverage.sh` turns \"every configured tree has been "
    "executed\" into a mutation-tested gate.** Four fixture trees cover NOTESTS "
    "(0 registered — a bench-only tree is not a gap), GAP (no log / 0 records), "
    "PARTIAL (fewer records than registered — a later partial ctest call replaced "
    "the full-run record) and OK, plus a mutation that empties a healthy log and "
    "must flip it to GAP. Real run: 29 test-bearing trees, 0 gaps, 16 partial "
    "(their full-suite evidence lives in `build/*.log`, not in LastTest.log) "
    "(SP230).\n"
)

marker = "- **The \"SIGHUP batch artifact\" was not inherent"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')

