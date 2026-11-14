# SP264 — 文档内联 typedef 别名与头文件一致性

## 背景

SP263 收尾候选：审计文档内联的**普通 typedef 别名**（此前查了宏值、函数签名、结构体、枚举）。

## 一、清点

- 头文件普通 typedef：**17** 个；文档内联：**17** 个，**0 个名字缺失**。
- 全部是 `ctx_owner<...>` 别名（`key`、`siv_key`、`mode_stream`、`xts`、
  `cmac`、`ghash`、`polyval`、`chacha20`、`poly1305`、`gcm_stream`、
  `ccm_stream`、`eax_stream`、`ocb_stream`、`ccp_stream`、`sha256`、
  `hmac_sha256`、`hkdf_sha256`）。
- **底层类型全部一致**。

## 二、一个探针缺陷：整块跳过

初版探针用 `if '{' in blk: continue` **跳过含结构体的代码块**——而
`docs/api/aead.en.md` 的 `ctx_owner` 别名块**与结构体同块**，导致
**0 个 typedef 被识别**（假阴性）。修正为**逐条匹配**（正则不含 `{}`，
天然排除结构体）后 17 个全部识别。
**教训**：与 D-540（空集通过）同族——**探针跳过整块 = 静默漏检**；
跳过必须基于**条目级**判断，不能基于**块级**。

## 三、新门禁

`scripts/check-doc-typedefs.py` 三项检查：
1. **名字存在性**——typedef 名必须在头文件中；
2. **底层类型一致**（空白归一化后逐字符比对）——普通 typedef 无函数体，
   底层类型就是全部契约；
3. **en/zh 对称**。

结果：**`RESULT: PASS -- 17 typedef declaration(s) match the headers, en/zh identical`**。

## 四、自测与变异

自测（`.opencode/tmp/sp264_selftest.py`）五个用例：

| 用例 | 期望 |
|---|---|
| 1 匹配 | rc=0 |
| 2 底层类型错 | type=2，missing=0 |
| 3 **多行 typedef** | rc=0（跨行解析正确） |
| 4 名字不存在 | missing=2 |
| 5 en/zh 不对称 | asym=1 |

| 变异 | 结果 |
|---|---|
| A：禁用底层类型比对 | **KILLED**（用例 2） |
| B：禁用名字存在性 | **KILLED**（用例 4，KeyError 被 `assert_reported` 捕获） |
| C：禁用 en/zh 对称 | **KILLED**（用例 5） |
| D：禁用空白归一化 | **KILLED**（用例 1） |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（新增 Python 门禁），编译门不适用。
十个文档门禁全部 rc=0。

## 未验证

- 只覆盖**普通 typedef**；`typedef struct`/`typedef enum` 由 SP262/263 覆盖；
- 底层类型比对是**文本级**（空白归一化，无宏展开）——`ctx_owner<..., 64>`
  与 `ctx_owner<..., AEAD_DEMO_CTX_BYTES>` 视为不同（用例 2 正是这样杀变异 A）；
- 头文件 17 个 typedef 全部在文档内联，覆盖率 100%。
