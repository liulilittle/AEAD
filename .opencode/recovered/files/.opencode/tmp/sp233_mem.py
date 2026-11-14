import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP233：重写 **4 个**向量生成器恢复两个 TLS 门禁的第 3 阶段——'
        '`scripts/gen_tls10_vectors.py`、`scripts/gen_sp5_tls_vectors.py`（纯确定性，输出与提交头'
        '**逐字节相同**）、`scripts/gen_legacy_oracle.py`、`scripts/gen_oracle_vectors.py`'
        '（驱动 oracle 二进制）。两个门禁改从 `scripts/` 调用并加 fail-closed 预检。'
        '写前先用独立探针证明可复现（关键：`aead_tls10_prf()` 把 secret **切半**，MD5 用前一半、'
        'SHA-1 用后一半；exporter label 是 `tctp-data-v1`，带上下文插 2 字节大端长度）。'
        '变异 A（去切分）/B（改 label）各自让对应门禁 EXIT=1 `GATE FAIL: composition vectors are '
        'stale`，还原后双绿；两门禁默认路径 **GATE PASS EXIT=0**；build-deliver 124/124。'
        'build/SP233-GENERATORS-RESTORED.md，D-481 已闭环。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP233 — 重写四个向量生成器，恢复两个 TLS 门禁的第 3 阶段
契约清点后确认需要 **4 个**生成器（sp5 门禁要两个）：两个确定性
（`gen_tls10_vectors.py`、`gen_sp5_tls_vectors.py`）+ 两个 oracle 驱动
（`gen_legacy_oracle.py`、`gen_oracle_vectors.py`），统一放 `scripts/`。
**写前可复现性证明**（独立 Python 探针，避免"生成器回显提交文件"的假测试）：
- TLS 1.0/1.1：`aead_tls10_prf()` 把 secret **切半**（MD5 前一半、SHA-1 后一半）；
  第一版用整个 secret 对不上，改切半后 master/keyblock 逐字节命中；转录 = 6 条
  固定消息（4 字节头 + `{0..7}`），六个值全部命中。
- sp5：SHA-256/SHA-384 两套；exporter label `tctp-data-v1`、seed `cr||sr`、
  带上下文插 2 字节大端长度；全部命中。
实现：两个门禁改从 `${ROOT_DIR}/scripts/` 调用，加 fail-closed 预检；
两个提交头的 provenance 行改为真实路径。**变异测试**：A 去掉 PRF 切分 →
diff rc=1、legacy EXIT=1 `GATE FAIL: composition vectors are stale`；
B 改 exporter label → diff rc=1、sp5 EXIT=1；还原后双绿。
端到端：两门禁默认路径 **GATE PASS EXIT=0**（15/15、12/12 + 向量阶段全过），
系统 OpenSSL 实测 3.0.13；build-deliver 124/124；tree-coverage 0 gap。
过程中修了两个自身缺陷：`validate()` 忘 `return cases`（两个 oracle 生成器各一次）；
sp5 门禁用 48 字节校验 TLS 1.3 的 exporter secret（应为 32，提交头就是证据）。
报告 `build/SP233-GENERATORS-RESTORED.md`，D-481 闭环。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

