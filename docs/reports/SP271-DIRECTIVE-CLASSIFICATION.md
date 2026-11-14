# SP271 — `#` 指令分类：统一两个门禁的家族覆盖规则

## 背景

SP270 收尾候选（D-562）：两个门禁对 `#` 行的处理**相反**——
`check-internal-comments.py` 跳过所有 `#` 行（延续家族），
`check-doc-api-comments.py` 从不跳过（保守）。同一条规则在 SP269 曾造成
**151 个误报**。本轮落地 D-562 的分类细化。

## 一、清点

- `src/` 内部头文件中，紧邻内联函数上方的预处理指令：**`if` ×1、`else` ×1**；
- `include/aead/` 中紧邻 `AEAD_API` 声明的：**`define` ×1**。

**当前代码库中规则歧义尚未造成实际错误**（只有 3 处指令），但规则本身
不分类是隐患。

## 二、统一规则

两个门禁现在用**同一套分类**：

| 指令类 | 对家族覆盖的作用 | 理由 |
|---|---|---|
| `#if` / `#ifdef` / `#ifndef` / `#else` / `#elif` / `#endif` | **延续**家族 | 它们包裹**同族函数的架构特定体**，不是 section 边界 |
| `#define` / `#include` / `#pragma` | **打断**家族 | 它们是 **section 边界**，跳过会让远处的注释看似覆盖本函数 |

**实现**：两处都改为 `re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)`
——只有条件编译指令延续家族。

## 三、自测与变异

`check-internal-comments.py` 自测新增**用例 7**：`#define` 打断家族 →
`#define` 之后的函数**未覆盖**（FAIL 且点名）。

| 变异 | 结果 |
|---|---|
| D：所有 `#` 行都跳过（旧模糊规则） | **KILLED**（用例 7） |
| 还原后 | selftest rc=0 |

`check-doc-api-comments.py` 的规则**未变**（本就从不跳过 `#` 行），
仅补上注释说明；其自测（SP269 用例 6）仍 PASS。

## 四、C0

本轮**无 C 代码改动**（只改两个 Python 门禁），编译门不适用。
两个门禁均 PASS；其余十四个门禁全部 rc=0。

## 五、验证

- `check-internal-comments.py`：20/20 覆盖；
- `check-doc-api-comments.py`：160/160 覆盖；
- 两个门禁的自测均 PASS；变异 D KILLED。

## 未验证

- 分类只覆盖**紧邻**函数的指令行；跨多行的 `#if` 块（如整个 section 被
  `#if` 包裹）未专门测试；
- `#elif` 只在理论列表中（当前代码库无 `#elif` 紧邻函数）；
- 未处理注释**内部**的 `#` 行（多行注释里出现 `#if` 字样）。
