# SP233 — 重写四个向量生成器，恢复两个 TLS 门禁的第 3 阶段

## 背景

SP232 发现 `tls-legacy-gate.sh` 与 `sp5-tls-gate.sh` 的第 3 阶段引用**仓库里不存在**的
Python 生成器（D-481）。用户定案：重写生成器、恢复第 3 阶段。

契约清点后确认需要 **4 个**生成器（不是 3 个——sp5 门禁要两个）：

| 生成器 | 门禁 | 性质 |
|---|---|---|
| `scripts/gen_tls10_vectors.py` | legacy | 纯确定性，输出必须与提交头**逐字节相同** |
| `scripts/gen_sp5_tls_vectors.py` | sp5 | 纯确定性，同上 |
| `scripts/gen_legacy_oracle.py` | legacy | 驱动 `tls_legacy_oracle` 二进制，结构校验 |
| `scripts/gen_oracle_vectors.py` | sp5 | 驱动 `tls_oracle` 二进制，结构校验 |

## 一、确定性推导的可复现性（先证后写）

写生成器之前先用独立 Python 探针证明提交头里的每个值都能从固定输入推导出来，
避免"生成器只是回显提交文件"的假测试：

- **TLS 1.0/1.1**：`master = PRF(premaster, "master secret", cr||sr)`、
  `keyblock = PRF(master, "key expansion", sr||cr)`、Finished 用
  `MD5(hs)||SHA1(hs)`。**关键**：`src/soft/kdf_soft.c:aead_tls10_prf()` 把 secret
  切成两半（`half = (len+1)/2`，MD5 用前一半、SHA-1 用后一半）——第一版探针用整个
  secret，对不上；改切分后 **master/keyblock 逐字节命中**。
  - 转录 `hs` = `tls10_client_flight()` 的 6 条消息（CH/SH/Cert/SKE/SHD/CKE），
    每条 = 4 字节头（type + 24 位大端长度）+ 固定体 `{0..7}`；
    `fin_s_full` 的转录再拼上客户端 Finished 消息。
  - 六个值（`md5_hs`/`sha1_hs`/`master`/`fin_c`/`fin_s`/`fin_s_full`）**全部命中**。
- **sp5（TLS 1.2/1.3）**：SHA-256 与 SHA-384 两套；exporter 用
  `label="tctp-data-v1"`、seed = `cr||sr`，带上下文时中间插 2 字节大端长度
  （`kdf_soft.c:aead_tls12_exporter()`）。`master256/keyblock256/fin_c256/fin_s256/
  exp256/exp_ctx256` 与 SHA-384 三个值**全部命中**。

## 二、实现

四个生成器放在 `scripts/`（与既有 `gen-kats.py`、`gen_ed25519_*.py` 同目录）。
两个门禁改为从 `${ROOT_DIR}/scripts/` 调用，并加 **fail-closed 预检**
（生成器缺失即 `GATE FAIL: generator missing`，不再让 python 抛难懂的 traceback）。

两个确定性生成器的输出与提交头 `diff -q` **逐字节相同**。两处提交头的第 1 行
provenance 从失效的 `build/.../gen_*.py` 改为真实路径 `scripts/gen_*.py`。

## 三、变异测试（第16条）

| 变异 | 直接 diff | 门禁 |
|---|---|---|
| 基线 | rc=0 / rc=0 | legacy EXIT=0、sp5 EXIT=0 |
| A：`gen_tls10_vectors.py` 去掉 secret 切分 | **rc=1** | **legacy EXIT=1**，`GATE FAIL: composition vectors are stale` |
| B：`gen_sp5_tls_vectors.py` exporter label 改 `tctp-data-v2` | **rc=1** | **sp5 EXIT=1**，同上 |
| 还原 | rc=0 / rc=0 | legacy EXIT=0、sp5 EXIT=0 |

## 四、端到端结果

- `tls-legacy-gate.sh`（默认路径，含第 3 阶段）：**GATE PASS，EXIT=0**，
  15/15 ctest + `legacy exporter vectors: regenerated and parsed OK` +
  `composition vectors: current`。
- `sp5-tls-gate.sh`（默认路径）：**GATE PASS，EXIT=0**，
  12/12 ctest + `oracle exporter vectors: regenerated and parsed OK` +
  `composition vectors: current`。
- 系统 OpenSSL 实测 `3.0.13 30 Jan 2024`，与提交头注释一致。
- `build-deliver` **124/124**；`check-tree-coverage.sh` **0 gap**。
- 四个生成器 `ast.parse` 全部通过。

## 五、修生成器时暴露的两个自身缺陷

1. `validate()` 忘记 `return cases` → `TypeError: 'NoneType' object is not iterable`（两个 oracle 生成器各犯一次）。
2. sp5 门禁用 `secret` 长度 48 校验全部用例，但 **TLS 1.3 捕获的是 exporter secret（32 字节）**——
   提交头 `sp5_tls_oracle.h` 里 `sp5_tls13_*_secret[32]` 就是证据。改为按版本区分
   （tls12→48、tls13→32）。

## 未验证

- `gen_legacy_oracle.py` 的输出**没有**回写提交头（真实握手值每次不同，门禁只做结构校验）。
- 两个门禁的 `--no-vectors` 逃生路径未跑。
- 生成器未在 clang 腿/其他架构上跑（它们只依赖 python3 标准库）。
