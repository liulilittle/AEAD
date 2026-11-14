import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **All 16 PARTIAL build trees have been re-executed in full; the tree-coverage gate "
    "now reports `0 gap(s), 0 partial` across 30 test-bearing trees.** Each tree was run with "
    "`ctest -j4 --output-on-failure` (cross trees pick up their emulator from "
    "`CMAKE_CROSSCOMPILING_EMULATOR` in their own CMakeCache.txt); all 16 exited 0 with "
    "`100% tests passed, 0 tests failed`. Their LastTest.log files were backed up to "
    "`build/sp237-logs/` first, so a failed rerun could not destroy the evidence that the tree "
    "had ever run. Mutation check: truncating `build-eddsa`'s LastTest.log to 3 records makes "
    "the gate report `PARTIAL tests=124 recorded=3`, and restoring it returns to 0 partial — "
    "so the all-zero result is real, not a vacuous pass (SP237).\n"
    "- **A coverage gate's value is exactly its ability to say \"this tree's last run was "
    "incomplete\".** PARTIAL is not a failure by design (only GAP fails), because a later "
    "`ctest -R`/`-N` legitimately rewrites LastTest.log; but a gate that has reported 16 "
    "PARTIAL for a long time is a gate nobody trusts. Once every tree has a complete record, "
    "the gate output becomes a genuine execution-coverage claim that `build-all.sh` stage 13 "
    "can stand behind (SP237, D-479).\n"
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

