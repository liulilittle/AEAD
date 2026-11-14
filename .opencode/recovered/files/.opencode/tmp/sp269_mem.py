import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP269：API 声明注释覆盖——160 个 `AEAD_API` 声明；无头文件注释 29 个'
    '（多为家族式），**头文件与 docs 都无的 3 个**：`aead_hmac_clear`、'
    '`aead_tls13_schedule_master`、`aead_tls13_schedule_clear`。'
    '**根因**：docs 只文档化 SHA-256 专用变体，**通用族**（`aead_hmac_*`、'
    '`aead_tls13_schedule_*`）作为公共 API 却完全未文档化。'
    '**修法**：头文件加 3 处注释 + `docs/api/aead_kdf.{en,zh}.md` 各加两节'
    '（通用 HMAC、TLS 1.3 密钥调度，覆盖 10 个函数）。'
    '**C0**：build-deliver 零错误、ctest **124/124**。'
    '新增门禁 `scripts/check-doc-api-comments.py`（游离注释 FAIL；'
    '既无头文件注释又不在 docs 的声明 FAIL；家族式覆盖合法）：**PASS**。'
    '**一处被证伪的启发式**：覆盖回溯跳过 `#define`/typedef → 151 误报；'
    '回退到只回溯连续声明（32 候选）+ docs 覆盖过滤 → 3 真实缺口。'
    '**变异 3/3 KILLED**（A 禁游离检测、B 忽略 docs、C 回溯跳过 #define）。'
    'build/SP269-API-COMMENT-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP269 — API 声明的注释覆盖：3 个未文档化的公共函数
**清点**：160 个 `AEAD_API` 声明；无头文件注释 29 个（多为家族式），
**头文件与 docs 都无的 3 个**：`aead_hmac_clear`、`aead_tls13_schedule_master`、
`aead_tls13_schedule_clear`。
**根因**：docs 只文档化 SHA-256 专用变体（`aead_hmac_sha256_*`），
**通用族**（`aead_hmac_*`、`aead_tls13_schedule_*`）作为公共 API 却完全未文档化。
**修法**：① 头文件加 3 处注释；② `docs/api/aead_kdf.{en,zh}.md` 各加两节
（"Generic HMAC (any digest)"、"TLS 1.3 key schedule (RFC 8446 §7.1)"，
覆盖整个通用族 10 个函数）。
**C0**：build-deliver 零错误零警告；ctest **124/124 通过**
（`perf_floor_headroom` 再次红是头文件改动后重建导致 hash 变化，重跑后 PASS）。
**新门禁** `scripts/check-doc-api-comments.py`：① **游离注释**（FAIL）——
注释块与后续声明之间有空行；② **未文档化**（FAIL）——既无头文件注释
（含家族式覆盖）又不在 `docs/api`；③ **家族式覆盖**——连续一组声明共享
上方一个注释合法（回溯连续声明到注释）。
**一处被证伪的启发式**：覆盖回溯跳过 `#define`/typedef/struct → **151 误报**
（把 section 分隔符当成可跳过的行）；回退到只回溯连续声明（32 候选），
再用 `docs/api` 覆盖过滤（29 个在 docs 中）→ **3 个真实缺口**。
**教训**：回溯规则每放宽一步，误报数量级上升——先用 docs 覆盖过滤。
**自测六用例**：有注释 PASS / **游离 FAIL（仅 detached 计数）** /
家族式覆盖 PASS / **未文档化 FAIL 且点名** / docs 已文档化 PASS /
**`#define` 隔开注释与声明 → 未覆盖**。
**变异 3/3 KILLED**：A（禁游离检测）、B（忽略 docs 覆盖）、
C（回溯跳过 `#define`）。
**自测修正**：初版用例 2 同时未文档化，变异 A 与"未文档化"检查共同杀死
（无法区分）；在 docs 中声明该函数后，变异 A 只被 detached 计数杀死。
报告 `build/SP269-API-COMMENT-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

