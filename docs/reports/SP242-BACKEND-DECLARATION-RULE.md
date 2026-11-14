# SP242 — 把"基准必须声明后端"提升为通用测量规则

## 背景

SP241 发现 `docs/performance.md` §9 的性能表整体失真（旧表测的是软回退路径），
并把根因（**基准不命名它测量的后端**）写进了 §9 内部说明。本轮把该规则从
"§9 的局部说明"提升为 §1 方法学的通用条款，并同步受其约束的其他表格。

## 一、新增 §1.9 "Name the backend you measured"

`docs/performance.md` §1 方法学（§1.1 TSC、§1.2 同进程 A/B/B/A、§1.6 setup 在
计时区外、§1.7 低于地板即 bug、§1.8 单次运行不可信）新增 §1.9：

- 每张性能表必须在**列头声明后端**（如 "Ours (auto, gfni)"）；
- 复现命令必须能切换后端（`AEAD_FORCE_BACKEND=soft` vs 分发器自身选择）；
- 跨分发器变更的比较必须注明库版本，或重新测量；
- 并点名：调用公开 `*_encrypt_blocks` 入口且从不设 `AEAD_FORCE_BACKEND` 的基准
  **无法满足**该要求，因为它不知道自己测了什么。

§1.6（setup 在计时区外）与 §1.9（声明后端）互补：前者管"两侧操作对称"，
后者管"测的是哪条路径"。二者是 SP241 那次失真的两个独立成因。

## 二、§7.2 补 digest 侧的后端声明与切换命令

`bench_digest` 同样不声明后端。补：

- 该表应读作"分发器在本机选择的后端"；
- digest 侧存在 `auto=0` tier（x86 的 `avx512`/`blake2-avx2`/`md5-avx2`、
  ppc64le 的 `ppc-sha`），比率若含它们，描述的是默认不走的路径；
- 给出 `AEAD_DIGEST_BACKEND=<tier>` 的切换命令。

**已验证该开关真实生效**（非空操作）：同一二进制同一算法，
SHA-256 auto=1.0521 cpb vs soft=6.2588 cpb（5.9x）。

## 三、§5 digest 表补后端列说明

原表未声明后端，违反新规则。补入**实测**的分发选择（取自
`test_digest_dispatch`，`AEAD_TEST_VERBOSE=1`）：

| 算法 | 分发选择 |
|---|---|
| MD5 | `md5-avx2` |
| SHA-1 / SHA-224 / SHA-256 | `shani` |
| SHA-384 / SHA-512 / SHA-512/224 / SHA-512/256 | `avx2` |
| SHA3-* / SHAKE* | `bmi` |
| BLAKE2b / BLAKE2s | `soft` |

**本节的自我纠正**：我最初按印象写成 "SHA3/SHAKE → `sha3_avx512`/`sha3_bmi`、
BLAKE2 → `blake2-avx2`"，与实测不符（实测 SHA3/SHAKE → `bmi`、BLAKE2 → `soft`），
已按 `test_digest_dispatch` 输出更正。若不复核就留在文档里，就是第三条
"文档声称与实际不符"。

§3/§4 表格无需逐表补充：§2 环境表已声明 "Best backend = `gfni`"，
§3/§4 继承该声明，符合 §1.9。

## 四、变异测试

| 变异 | 结果 |
|---|---|
| 把 §5 的 MD5 后端声明由 `md5-avx2` 改为 `soft` | **KILLED**：与 `test_digest_dispatch` 实测比对，`*** CAUGHT ***` |
| 还原后 sha256 | 与变异前逐字节一致 |
| 可证伪性前提验证 | SHA-256 auto=1.0521 vs soft=6.2588 cpb ⇒ 数字确实随后端变化，声明后端是**承载性**而非装饰性 |

## 未验证

- §5 表格的 1-MiB 列声称"同一选择"，但未逐算法复测 1 MiB 口径（沿用了原文声明）。
- 其余语言的 `docs/api/*.zh.md` 未同步该规则（该规则属 `performance.md` 方法学，
  不涉及 API 文档）。
