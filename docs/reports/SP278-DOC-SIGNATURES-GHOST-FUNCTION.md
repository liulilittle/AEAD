# SP278 — `check-doc-signatures.py` 的幽灵函数名盲区与注释误匹配

## 背景

SP277 收尾候选：`check-doc-signatures.py` 的盲区——文档内联头文件
**不存在的函数名**（幽灵函数）→ `if n not in hdr: continue` **静默跳过**
（与 D-571/D-573/D-577/D-578 同族）。

## 一、盲区确认

探针（`.opencode/tmp/sp278_probe.py`）构造夹具：

| 块 | 内容 | 旧行为 |
|---|---|---|
| `aead_ghost(int a)` | 头文件无 | **静默跳过** |
| `aead_foo(int a, ...)` | 缩写 | 跳过（计数 `abbrev`） |
| `aead_foo(long a, int b)` | 错误签名 | FAIL（正确） |

## 二、修法

`n not in hdr` 时 **FAIL** 并打印 `<not declared in any public header>`。

**但直接修产生 79 个误报**——`DECL` 正则匹配了文档**散文中的小写词**
（`modes`、`context`、`time`、`of`、`defect`），因为 `docs/api/*.md`
不是纯代码块。两处修正：

1. **只扫代码块**：新增 `code_blocks()`，只对 fenced block 内的文本跑 `DECL`。
2. **块内剥注释**：`DECL` 的 `ret` 组非贪婪，注释 `*/` 后的声明会被
   误匹配（`variant (RFC 8032 §5.2) */\naead_status aead_ed448ph_sign(...)`
   → `variant` 被当成函数名）。先 `strip_comments(block)`。

真树：**0 误报**（`semantic signature mismatches: 0`），探针正确。

## 三、自测与变异

自测（`.opencode/tmp/sp278_selftest.sh`）六项：真树 PASS / 幽灵函数 FAIL /
错误签名 FAIL / 正确签名 PASS / 注释后声明不误报 / 散文忽略。

| 变异 | 结果 |
|---|---|
| A：幽灵函数静默跳过（旧行为） | **KILLED** |
| B：块内剥注释禁用 | **KILLED** |
| C：代码块限制移除 | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-signatures.py` 真树 PASS；17 个门禁全部 PASS。

## 未验证

- **`abbrev`（`...` 缩写）计数无上限**——可被滥用（把错误签名写成 `...`
  绕过检查）。当前 6 个缩写是**有意的**（`aead_gcm_stream_init_decrypt(...)`
  表示"与同名 `_init` 相同，方向不同"），门禁无法验证这种等价性，
  收紧会误报真实文档。记为**已知限制**。
- 未测 `docs/api/*.zh.md` 的幽灵函数（只测了 en）；
- 未测多行声明中注释在**中间**的情况。
